package main

import (
	_ "embed"
	"encoding/json"
	"fmt"
	"log"
	"os"
	"regexp"
	"sort"
	"strings"
	"text/template"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
)

const (
	multiValueClassName = "Section"
	rootClassName       = "Config"
)

//go:embed templates/ConfigTypes.hpp.tmpl
var configTypesHeaderTemplate string

//go:embed templates/ConfigTypes.cpp.tmpl
var configTypesCppTemplate string

//go:embed enum_registry.json
var enumRegistryJSON string

type SectionMember struct {
	Name        string
	Type        string
	IsVector    bool
	Description string
}

type FieldMember struct {
	Name         string
	FieldName    string
	Type         string
	DefaultValue string
	Description  string
	IsEnum       bool
	EnumValues   []EnumValue
	IsExternal   bool // True if using an external registered enum
}

type EnumValue struct {
	Name  string
	Value string
}

type NamespaceData struct {
	Name            string
	Classes         []ClassData
	ExternalHeaders []string // Headers to include for external enums
}

// EnumRegistry holds the configuration for external enum types
type EnumRegistry struct {
	Enums map[string]RegisteredEnum `json:"enums"`
}

type RegisteredEnum struct {
	Type         string            `json:"type"`
	Header       string            `json:"header"`
	ValueMapping map[string]string `json:"valueMapping"`
}

type ClassData struct {
	ClassName    string
	Members      []SectionMember
	FieldMembers []FieldMember
	Description  string
}

// Global enum registry
var enumRegistry *EnumRegistry

func main() {
	err := run()
	if err != nil {
		log.Fatal(err)
	}
}

func loadEnumRegistry() error {
	enumRegistry = &EnumRegistry{}
	err := json.Unmarshal([]byte(enumRegistryJSON), enumRegistry)
	if err != nil {
		return fmt.Errorf("error parsing enum registry: %v", err)
	}
	return nil
}

func run() error {
	// Load the enum registry
	err := loadEnumRegistry()
	if err != nil {
		return err
	}
	// Check for output directory argument
	if len(os.Args) < 2 {
		return fmt.Errorf("usage: %s <output_directory>", os.Args[0])
	}
	outputDir := os.Args[1]

	configSchema := schema.GetConfigSchema()

	// class data for the template
	var namespaceData []NamespaceData
	// nested classes to construct nested class names
	var namespace string
	// schema path to track field locations for enum registry lookups
	var schemaPath string
	processSchema(&configSchema, &namespaceData, namespace, schemaPath)

	// Invert the order of namespaceData to have the root namespace last
	for i, j := 0, len(namespaceData)-1; i < j; i, j = i+1, j-1 {
		namespaceData[i], namespaceData[j] = namespaceData[j], namespaceData[i]
	}

	// Process ConfigTypes.gen.cpp template
	err = processTemplate(fmt.Sprintf("%s/ConfigTypes.gen.cpp", outputDir), "ConfigTypes.gen.cpp", configTypesCppTemplate, &namespaceData)
	if err != nil {
		return fmt.Errorf("error processing ConfigTypes.gen.cpp template: %v", err)
	}

	// Process ConfigTypes.gen.hpp template
	err = processTemplate(fmt.Sprintf("%s/ConfigTypes.gen.hpp", outputDir), "ConfigTypes.gen.hpp", configTypesHeaderTemplate, &namespaceData)
	if err != nil {
		return fmt.Errorf("error processing ConfigTypes.gen.hpp template: %v", err)
	}

	return nil
}

func processTemplate(outputPath string, name string, tmpl string, namespaceData *[]NamespaceData) error {
	funcMap := template.FuncMap{
		"formatDoxygenComment": formatDoxygenComment,
	}

	parsedTmpl, err := template.New(name).Funcs(funcMap).Parse(tmpl)
	if err != nil {
		return fmt.Errorf("error parsing template: %v", err)
	}

	outputFile, err := os.Create(outputPath)
	if err != nil {
		return fmt.Errorf("error creating output file: %v", err)
	}
	defer outputFile.Close()

	err = parsedTmpl.Execute(outputFile, namespaceData)
	if err != nil {
		return fmt.Errorf("error executing template: %v", err)
	}

	fmt.Printf("Generated %s\n", outputPath)
	return nil
}

func processSchema(schema *schema.SectionSchema, namespaceData *[]NamespaceData, namespace string, schemaPath string) {
	class := ClassData{
		ClassName:   className(schema.Key),
		Members:     []SectionMember{},
		Description: schema.Description,
	}

	// Update schema path for this level
	if schemaPath == "" {
		schemaPath = schema.Key
	} else if schema.Key != "" {
		schemaPath = schemaPath + "." + schema.Key
	}

	for _, section := range schema.Sections {
		sectionClassName := fmt.Sprintf("%s::%s", classNameToNamespace(class.ClassName), className(section.Key))
		memberName := section.Key
		description := section.Description
		is_vector := false
		if section.MultiValued {
			memberName = "sections"
			description = "List of " + schema.Name + " sections."
			is_vector = true
		}
		member := SectionMember{
			Name:        memberName,
			Type:        "",
			Description: description,
			IsVector:    is_vector,
		}
		member.Type = sectionClassName
		class.Members = append(class.Members, member)
	}

	ns := findNamespace(namespaceData, namespace)

	for _, field := range schema.Fields {
		// Build full field path for registry lookup
		fieldPath := schemaPath + "." + field.Name
		fieldTypeName, isEnum, enumValues, isExternal := fieldTypeWithEnum(field, ns, fieldPath)
		member := FieldMember{
			Name:         fieldMemberName(field.Name),
			FieldName:    field.Name,
			Type:         fieldTypeName,
			DefaultValue: fieldDefaultValue(field, isExternal, fieldPath),
			Description:  field.Description,
			IsEnum:       isEnum,
			EnumValues:   enumValues,
			IsExternal:   isExternal,
		}
		class.FieldMembers = append(class.FieldMembers, member)
	}

	ns.Classes = append(ns.Classes, class)

	for _, section := range schema.Sections {
		processSchema(&section, namespaceData, appendToNamespace(namespace, class.ClassName), schemaPath)
	}
}

func fieldMemberName(fieldName string) string {
	parts := strings.Split(fieldName, "-")
	for i := 1; i < len(parts); i++ {
		if len(parts[i]) > 0 {
			parts[i] = strings.ToUpper(parts[i][:1]) + parts[i][1:]
		}
	}
	return strings.Join(parts, "")
}

func fieldDefaultValue(field schema.FieldSchema, isExternal bool, fieldPath string) string {
	if field.DefaultValue == nil || field.DefaultValue.String() == "" {
		return ""
	}

	if field.Constraints != nil {
		if _, ok := field.Constraints.(schema.ListConstraint); ok && field.ValueType == schema.StringType {
			// Check if this field uses an external enum
			if registeredEnum, found := enumRegistry.Enums[fieldPath]; found && isExternal {
				// Use the external enum type for the default value
				if defaultEnumValue, ok := registeredEnum.ValueMapping[field.DefaultValue.String()]; ok {
					// Use the fully qualified type name for the default value
					return fmt.Sprintf("%s::%s", registeredEnum.Type, defaultEnumValue)
				}
			}
			// No registered enum - fall back to string default value
			if field.DefaultValue != nil {
				return fmt.Sprintf("\"%s\"", field.DefaultValue.String())
			}
			return "\"\""
		}
	}

	switch field.ValueType {
	case schema.StringType:
		if field.DefaultValue != nil {
			return fmt.Sprintf("\"%s\"", field.DefaultValue.String())
		}
		return "\"\""
	case schema.BoolType:
		if field.DefaultValue != nil {
			if field.DefaultValue.String() == "true" {
				return "true"
			}
			return "false"
		}
		return "false"
	case schema.FloatType:
		if field.DefaultValue != nil {
			return field.DefaultValue.String()
		}
		return "0.0"
	case schema.StringListType:
		if field.DefaultValue != nil {
			return field.DefaultValue.String()
		}
		return "{}"
	default:
		return ""
	}
}

func fieldType(field schema.FieldSchema) string {
	switch field.ValueType {
	case schema.StringType:
		return "std::string"
	case schema.BoolType:
		return "bool"
	case schema.FloatType:
		return "float"
	case schema.StringListType:
		return "std::vector<std::string>"
	default:
		return "std::string" // default to string for unknown types
	}
}

func fieldTypeWithEnum(field schema.FieldSchema, ns *NamespaceData, fieldPath string) (string, bool, []EnumValue, bool) {
	// Check if the field has a ListConstraint (inList)
	if field.Constraints != nil {
		if listConstraint, ok := field.Constraints.(schema.ListConstraint); ok && field.ValueType == schema.StringType {
			// First, check if this field is registered with an external enum
			if registeredEnum, found := enumRegistry.Enums[fieldPath]; found {
				// Validate that all schema values have a mapping
				var missingMappings []string
				for _, schemaValue := range listConstraint.Values {
					if _, hasMapped := registeredEnum.ValueMapping[schemaValue]; !hasMapped {
						missingMappings = append(missingMappings, schemaValue)
					}
				}

				if len(missingMappings) > 0 {
					log.Fatalf("ERROR: Incomplete enum registry for field '%s'\n"+
						"  Registered enum type: %s\n"+
						"  Missing mappings for values: %v\n"+
						"  Please add these values to valueMapping in enum_registry.json",
						fieldPath, registeredEnum.Type, missingMappings)
				}

				// Add the header to external headers if not already present
				headerAlreadyIncluded := false
				for _, h := range ns.ExternalHeaders {
					if h == registeredEnum.Header {
						headerAlreadyIncluded = true
						break
					}
				}
				if !headerAlreadyIncluded {
					ns.ExternalHeaders = append(ns.ExternalHeaders, registeredEnum.Header)
				}

				// Build enum values from the value mapping
				var enumValues []EnumValue
				for schemaValue, enumName := range registeredEnum.ValueMapping {
					enumValues = append(enumValues, EnumValue{
						Name:  enumName,
						Value: schemaValue,
					})
				}


				// Sort enum values by schema value for deterministic output
				sort.Slice(enumValues, func(i, j int) bool {
					return enumValues[i].Value < enumValues[j].Value
				})
				// Return the fully qualified external type
				return registeredEnum.Type, true, enumValues, true
			}

			// No external enum registered, fall back to string type (not generating enum)
			return "std::string", false, nil, false
		}
	}

	return fieldType(field), false, nil, false
}

func appendToNamespace(namespace string, className string) string {
	part := classNameToNamespace(className)
	if namespace == "" {
		return part
	}
	return namespace + "::" + part
}

func classNameToNamespace(className string) string {
	// Converts "ClassName" to "class_name"
	// split by capital letters
	re := regexp.MustCompile(`[A-Z][^A-Z]*`)
	parts := re.FindAllString(className, -1)
	for i, part := range parts {
		parts[i] = strings.ToLower(part)
	}
	return strings.Join(parts, "_")
}

func findNamespace(data *[]NamespaceData, name string) *NamespaceData {
	for i, ns := range *data {
		if ns.Name == name {
			return &(*data)[i]
		}
	}
	newNS := NamespaceData{
		Name:    name,
		Classes: []ClassData{},
	}
	*data = append(*data, newNS)
	return &(*data)[len(*data)-1]
}

func className(sectionKey string) string {
	if sectionKey == "" {
		return multiValueClassName
	}
	if sectionKey == "root" {
		return rootClassName
	}
	return capitalize(sectionKey)
}

func capitalize(s string) string {
	if s == "" {
		return s
	}
	return strings.ToUpper(s[:1]) + s[1:]
}

func formatDoxygenComment(description string, indent string) string {
	if description == "" {
		return ""
	}

	note := "@note AUTOGENERATED CODE; Do not hand edit. See header at top of this file for info."

	// Split description into lines and handle multi-line descriptions
	lines := strings.Split(description, "\n")
	var result strings.Builder

	result.WriteString(fmt.Sprintf("%s/**\n", indent))
	for _, line := range lines {
		trimmedLine := strings.TrimSpace(line)
		result.WriteString(fmt.Sprintf("%s * %s\n", indent, trimmedLine))
	}
	result.WriteString(fmt.Sprintf("%s *\n", indent))
	result.WriteString(fmt.Sprintf("%s * %s\n", indent, note))
	result.WriteString(fmt.Sprintf("%s */", indent))

	return result.String()
}
