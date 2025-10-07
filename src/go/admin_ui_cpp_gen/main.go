package main

import (
	_ "embed"
	"fmt"
	"log"
	"os"
	"regexp"
	"strings"
	"text/template"

	"github.com/rstudio/rstudio-pro/src/go/admin_ui/schema"
)

//go:embed templates/ConfigTypes.hpp.tmpl
var configTypesHeaderTemplate string

//go:embed templates/ConfigTypes.cpp.tmpl
var configTypesCppTemplate string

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
}

type NamespaceData struct {
	Name    string
	Classes []ClassData
}

type ClassData struct {
	ClassName    string
	Members      []SectionMember
	FieldMembers []FieldMember
	Key          string
	Description  string
}

func main() {
	err := run()
	if err != nil {
		log.Fatal(err)
	}
}

func run() error {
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
	processSchema(&configSchema, &namespaceData, namespace)

	// Invert the order of namespaceData to have the root namespace last
	for i, j := 0, len(namespaceData)-1; i < j; i, j = i+1, j-1 {
		namespaceData[i], namespaceData[j] = namespaceData[j], namespaceData[i]
	}

	// Process ConfigTypes.gen.cpp template
	err := processTemplate(fmt.Sprintf("%s/ConfigTypes.gen.cpp", outputDir), "ConfigTypes.gen.cpp", configTypesCppTemplate, &namespaceData)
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

func processSchema(schema *schema.SectionSchema, namespaceData *[]NamespaceData, namespace string) {
	class := ClassData{
		ClassName:   className(schema.Key),
		Members:     []SectionMember{},
		Description: schema.Description,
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

	for _, field := range schema.Fields {
		member := FieldMember{
			Name:         fieldMemberName(field.Name),
			FieldName:    field.Name,
			Type:         fieldType(field),
			DefaultValue: fieldDefaultValue(field),
			Description:  field.Description,
		}
		class.FieldMembers = append(class.FieldMembers, member)
	}

	ns := findNamespace(namespaceData, namespace)
	ns.Classes = append(ns.Classes, class)

	for _, section := range schema.Sections {
		processSchema(&section, namespaceData, appendToNamespace(namespace, class.ClassName))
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

func fieldDefaultValue(field schema.FieldSchema) string {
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
		return "Section"
	}
	if sectionKey == "root" {
		return "Config"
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
