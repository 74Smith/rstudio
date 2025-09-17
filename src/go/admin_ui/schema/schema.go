/*
 * schema.go
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
package schema

import (
	_ "embed"
	"encoding/json"
	"fmt"
	"reflect"
	"regexp"
	"strings"
)

//go:embed schema.json
var RawSchema []byte

var parsedSchema *SectionSchema = nil

type AttributeTypeError struct {
	ExpectedType string
	Attribute    string
	ActualValue  any
}

func (e AttributeTypeError) Error() string {
	return fmt.Sprintf("Attribute '%s' must be of type %s. Found value: %v", e.Attribute, e.ExpectedType, e.ActualValue)
}

type RequiredAttributeError struct {
	Attribute string
}

func (e RequiredAttributeError) Error() string {
	return fmt.Sprintf("Attribute '%s' is required", e.Attribute)
}

type UnknownAttributeError struct {
	Attribute string
}

func (e UnknownAttributeError) Error() string {
	return fmt.Sprintf("Unknown attribute '%s'", e.Attribute)
}

func GetConfigSchema() SectionSchema {
	if parsedSchema == nil {
		schema, err := NewConfigSchemaFromBytes(RawSchema)
		if err != nil {
			panic(err)
		}
		parsedSchema = schema
	}
	return *parsedSchema
}

func NewConfigSchemaFromBytes(data []byte) (*SectionSchema, error) {
	schema := &SectionSchema{}
	err := json.Unmarshal(data, &schema)
	if err != nil {
		return nil, fmt.Errorf("Error parsing configuration schema: %s", err)
	}
	return schema, nil
}

type ValueType int

func (v ValueType) String() string {
	switch v {
	case StringType:
		return "text"
	case BoolType:
		return "boolean"
	case FloatType:
		return "numeric"
	case StringListType:
		return "text list"
	default:
		return "unknown"
	}
}

func (v *ValueType) UnmarshalJSON(data []byte) error {
	var s string
	err := json.Unmarshal(data, &s)
	if err != nil {
		return err
	}
	switch s {
	case "string":
		*v = StringType
	case "boolean":
		*v = BoolType
	case "float":
		*v = FloatType
	case "string-list":
		*v = StringListType
	default:
		return &AttributeTypeError{Attribute: "type", ExpectedType: "string, boolean, float, or string-list", ActualValue: s}
	}
	return nil
}

const (
	StringType = iota
	BoolType
	FloatType
	StringListType
)

type Value interface {
	Type() ValueType
	String() string
}

type StringValue struct {
	Value string
}

func (v StringValue) Type() ValueType { return StringType }
func (v StringValue) String() string  { return v.Value }
func (v StringValue) MarshalJSON() ([]byte, error) {
	return json.Marshal(v.Value)
}

type BoolValue struct {
	Value bool
}

func (v BoolValue) Type() ValueType { return BoolType }
func (v BoolValue) String() string  { return fmt.Sprintf("%v", v.Value) }
func (v BoolValue) MarshalJSON() ([]byte, error) {
	return json.Marshal(v.Value)
}

type FloatValue struct {
	Value float64
}

func (v FloatValue) Type() ValueType { return FloatType }
func (v FloatValue) String() string  { return fmt.Sprintf("%v", v.Value) }
func (v FloatValue) MarshalJSON() ([]byte, error) {
	return json.Marshal(v.Value)
}

type StringListValue struct {
	Value []string
}

func (v StringListValue) Type() ValueType { return StringListType }
func (v StringListValue) String() string {
	return strings.Join(v.Value, ",")
}
func (v StringListValue) MarshalJSON() ([]byte, error) {
	return json.Marshal(v.Value)
}

type ConstraintType int

const (
	RequiredConstraintType ConstraintType = iota
	UriConstraintType
	SectionsConstraintType
	ListConstraintType
	RangeConstraintType
	PatternConstraintType
)

type ConstraintsSchema interface {
	GetType() ConstraintType
	IsRequired() bool
}

type RequiredConstraint struct {
	Required bool `json:"required"`
}

func (c RequiredConstraint) GetType() ConstraintType { return RequiredConstraintType }
func (c RequiredConstraint) IsRequired() bool        { return c.Required }

type UriConstraint struct {
	RequiredConstraint
	Uri string `json:"fromUri"`
}

func (c UriConstraint) GetType() ConstraintType { return UriConstraintType }

type SectionsConstraint struct {
	RequiredConstraint
	Key string `json:"fromSections"`
}

func (c SectionsConstraint) GetType() ConstraintType { return SectionsConstraintType }

type ListConstraint struct {
	RequiredConstraint
	Values []string `json:"inList"`
}

func (c ListConstraint) GetType() ConstraintType { return ListConstraintType }

type RangeConstraint struct {
	RequiredConstraint
	Min          *float64 `json:"minimum"`
	Max          *float64 `json:"maximum"`
	ExclusiveMin *float64 `json:"exclusiveMinimum"`
	ExclusiveMax *float64 `json:"exclusiveMaximum"`
}

func (c RangeConstraint) GetType() ConstraintType { return RangeConstraintType }

type PatternConstraintDefinition struct {
	Regexp *regexp.Regexp `json:"regexp"`
	Error  string         `json:"error"`
}

type PatternConstraint struct {
	RequiredConstraint
	Pattern PatternConstraintDefinition `json:"pattern"`
}

func (c PatternConstraint) GetType() ConstraintType { return PatternConstraintType }

func parseConstraintsSchema(m *map[string]any) (ConstraintsSchema, error) {
	if constraints, ok := (*m)["constraints"]; ok {
		constraints, ok := constraints.(map[string]any)
		if !ok {
			return nil, &AttributeTypeError{Attribute: "constraints", ExpectedType: "object", ActualValue: constraints}
		}
		required := false
		f, _ := reflect.TypeFor[RequiredConstraint]().FieldByName("Required")
		requiredTag := f.Tag.Get("json")
		if r, ok := constraints[requiredTag]; ok {
			if r, ok := r.(bool); ok {
				required = r
			} else {
				return nil, &AttributeTypeError{Attribute: requiredTag, ExpectedType: "boolean", ActualValue: r}
			}
		}

		f, _ = reflect.TypeFor[SectionsConstraint]().FieldByName("Key")
		fromKeyTag := f.Tag.Get("json")
		if _, isFromKey := constraints[fromKeyTag]; isFromKey {
			fromKey, ok := constraints[fromKeyTag].(string)
			if !ok {
				return nil, &AttributeTypeError{Attribute: fromKeyTag, ExpectedType: "string", ActualValue: fromKey}
			}
			return SectionsConstraint{
				RequiredConstraint: RequiredConstraint{Required: required},
				Key:                fromKey,
			}, nil
		}

		f, _ = reflect.TypeFor[UriConstraint]().FieldByName("Uri")
		fromUriTag := f.Tag.Get("json")
		if _, isFromUri := constraints[fromUriTag]; isFromUri {
			fromUri, ok := constraints[fromUriTag].(string)
			if !ok {
				return nil, &AttributeTypeError{Attribute: fromUriTag, ExpectedType: "string", ActualValue: fromUri}
			}
			return UriConstraint{
				RequiredConstraint: RequiredConstraint{Required: required},
				Uri:                fromUri,
			}, nil
		}

		f, _ = reflect.TypeFor[ListConstraint]().FieldByName("Values")
		inListTag := f.Tag.Get("json")
		if _, isInList := constraints[inListTag]; isInList {
			inList, ok := constraints[inListTag].([]any)
			if !ok {
				return nil, &AttributeTypeError{Attribute: inListTag, ExpectedType: "[]string", ActualValue: inList}
			}
			var values []string
			for _, v := range inList {
				if s, ok := v.(string); ok {
					values = append(values, s)
				} else {
					return nil, &AttributeTypeError{Attribute: inListTag, ExpectedType: "[]string", ActualValue: v}
				}
			}
			return ListConstraint{
				RequiredConstraint: RequiredConstraint{Required: required},
				Values:             values,
			}, nil
		}

		f, _ = reflect.TypeFor[PatternConstraint]().FieldByName("Pattern")
		patternTag := f.Tag.Get("json")
		if _, isPattern := constraints[patternTag]; isPattern {
			patternDef, ok := constraints[patternTag].(map[string]any)
			if !ok {
				return nil, &AttributeTypeError{Attribute: patternTag, ExpectedType: "object", ActualValue: patternDef}
			}
			regexpField, _ := reflect.TypeFor[PatternConstraintDefinition]().FieldByName("Regexp")
			regexpTag := regexpField.Tag.Get("json")
			pattern, ok := patternDef[regexpTag].(string)
			if !ok {
				return nil, &AttributeTypeError{Attribute: regexpTag, ExpectedType: "string", ActualValue: pattern}
			}
			patternRegexp, err := regexp.Compile(pattern)
			if err != nil {
				return nil, err
			}
			errorField, _ := reflect.TypeFor[PatternConstraintDefinition]().FieldByName("Error")
			errorTag := errorField.Tag.Get("json")
			errorMessage, ok := patternDef[errorTag].(string)
			if !ok {
				return nil, &AttributeTypeError{Attribute: regexpTag, ExpectedType: "string", ActualValue: errorMessage}
			}
			return PatternConstraint{
				RequiredConstraint: RequiredConstraint{Required: required},
				Pattern:            PatternConstraintDefinition{
					Regexp: patternRegexp,
					Error: errorMessage,
				},
			}, nil
		}

		e := reflect.TypeFor[RangeConstraint]()
		f, _ = e.FieldByName("Min")
		minTag := f.Tag.Get("json")
		_, isMin := constraints[minTag]
		f, _ = e.FieldByName("Max")
		maxTag := f.Tag.Get("json")
		_, isMax := constraints[maxTag]
		f, _ = e.FieldByName("ExclusiveMin")
		exclusiveMinTag := f.Tag.Get("json")
		_, isExclusiveMin := constraints[exclusiveMinTag]
		f, _ = e.FieldByName("ExclusiveMax")
		exclusiveMaxTag := f.Tag.Get("json")
		_, isExclusiveMax := constraints[exclusiveMaxTag]
		if isMin || isMax || isExclusiveMin || isExclusiveMax {
			var min, max, exclusiveMin, exclusiveMax *float64
			if isMin {
				if minVal, ok := constraints[minTag].(float64); ok {
					min = &minVal
				} else {
					return nil, &AttributeTypeError{Attribute: minTag, ExpectedType: "float", ActualValue: min}
				}
			}
			if isMax {
				if maxVal, ok := constraints[maxTag].(float64); ok {
					max = &maxVal
				} else {
					return nil, &AttributeTypeError{Attribute: maxTag, ExpectedType: "float", ActualValue: max}
				}
			}
			if isExclusiveMin {
				if exclusiveMinVal, ok := constraints[exclusiveMinTag].(float64); ok {
					exclusiveMin = &exclusiveMinVal
				} else {
					return nil, &AttributeTypeError{Attribute: exclusiveMaxTag, ExpectedType: "float", ActualValue: exclusiveMin}
				}
			}
			if isExclusiveMax {
				if exclusiveMaxVal, ok := constraints[exclusiveMaxTag].(float64); ok {
					exclusiveMax = &exclusiveMaxVal
				} else {
					return nil, &AttributeTypeError{Attribute: exclusiveMaxTag, ExpectedType: "float", ActualValue: exclusiveMax}
				}
			}
			return RangeConstraint{
				RequiredConstraint: RequiredConstraint{Required: required},
				Min:                min,
				Max:                max,
				ExclusiveMin:       exclusiveMin,
				ExclusiveMax:       exclusiveMax,
			}, nil
		}

		if required {
			return RequiredConstraint{Required: required}, nil
		}

		return nil, &AttributeTypeError{Attribute: "constraints", ExpectedType: "object with at least one of 'required', 'fromKey', 'fromUri', 'inList', 'pattern', 'min', 'max', 'exclusiveMin', or 'exclusiveMax'", ActualValue: constraints}
	}
	return nil, nil
}

// When we need to handle a field in a custom way, we set json:"-" and use the field tag to specify the field instead
type FieldSchema struct {
	Name         string            `json:"name,required"`
	Description  string            `json:"description,required"`
	Source       string            `json:"source"`
	Secure       bool              `json:"secure"`
	Constraints  ConstraintsSchema `json:"-" field:"constraints"`
	ValueType    ValueType         `json:"type,required"`
	DefaultValue Value             `json:"-" field:"default,required"`
}

func (f *FieldSchema) GetKey() string {
	return f.Name
}

func (f *FieldSchema) UnmarshalJSON(data []byte) error {
	m, err := validateAttributes(data, f)
	if err != nil {
		return err
	}
	type Alias FieldSchema
	if err := json.Unmarshal(data, (*Alias)(f)); err != nil {
		return err
	}

	defaultValue, ok := (*m)["default"]
	if !ok {
		return &RequiredAttributeError{Attribute: "default"}
	}

	if defaultValue != nil {
		switch f.ValueType {
		case StringType:
			if s, ok := defaultValue.(string); ok {
				f.DefaultValue = &StringValue{Value: s}
			} else {
				return &AttributeTypeError{Attribute: "default", ExpectedType: f.ValueType.String(), ActualValue: defaultValue}
			}
		case BoolType:
			if b, ok := defaultValue.(bool); ok {
				f.DefaultValue = &BoolValue{Value: b}
			} else {
				return &AttributeTypeError{Attribute: "default", ExpectedType: f.ValueType.String(), ActualValue: defaultValue}
			}
		case FloatType:
			if n, ok := defaultValue.(float64); ok {
				f.DefaultValue = &FloatValue{Value: n}
			} else {
				return &AttributeTypeError{Attribute: "default", ExpectedType: f.ValueType.String(), ActualValue: defaultValue}
			}
		case StringListType:
			if list, ok := defaultValue.([]any); ok {
				var strList []string
				for _, v := range list {
					if s, ok := v.(string); ok {
						strList = append(strList, s)
					} else {
						return &AttributeTypeError{Attribute: "default", ExpectedType: "[]string", ActualValue: defaultValue}
					}
				}
				f.DefaultValue = &StringListValue{Value: strList}
			} else {
				return &AttributeTypeError{Attribute: "default", ExpectedType: f.ValueType.String(), ActualValue: defaultValue}
			}
		default:
			return &AttributeTypeError{Attribute: "type", ExpectedType: f.ValueType.String(), ActualValue: defaultValue}
		}
	}

	constraints, errors := parseConstraintsSchema(m)
	if errors != nil {
		return errors
	}
	if constraints != nil {
		f.Constraints = constraints
	}

	return nil
}

type SectionSchema struct {
	Name        string            `json:"name,required"`
	Key         string            `json:"key,required"`
	Source      string            `json:"source"`
	Description string            `json:"description"`
	DocUrl      string            `json:"docUrl"`
	DocUrlLabel string            `json:"docUrlLabel"`
	Sections    []SectionSchema   `json:"sections"`
	Constraints ConstraintsSchema `json:"-" field:"constraints"`
	MultiValued bool              `json:"multiValued"`
	Fields      []FieldSchema     `json:"fields"`
}

func (s *SectionSchema) GetKey() string {
	return s.Key
}

func (s *SectionSchema) UnmarshalJSON(data []byte) error {
	m, err := validateAttributes(data, s)
	if err != nil {
		return err
	}
	type Alias SectionSchema
	if err := json.Unmarshal(data, (*Alias)(s)); err != nil {
		return err
	}
	constraints, errors := parseConstraintsSchema(m)
	if errors != nil {
		return errors
	}
	if constraints != nil {
		s.Constraints = constraints
	}
	return nil
}

func validateAttributes(data []byte, schemaObject any) (*map[string]any, error) {
	requiredAttributes := make(map[string]bool)
	allAttributes := make(map[string]bool)

	t := reflect.TypeOf(schemaObject).Elem()
	for i := range t.NumField() {
		field := t.Field(i)
		tags := field.Tag.Get("json")
		tagsArr := strings.Split(tags, ",")
		var attrTag string
		if tagsArr[0] == "-" {
			tags = field.Tag.Get("field")
			tagsArr = strings.Split(tags, ",")
			attrTag = tagsArr[0]
		} else {
			attrTag = tagsArr[0]
		}
		allAttributes[attrTag] = true
		if strings.Contains(tags, "required") {
			requiredAttributes[attrTag] = true
		}
	}
	var f any
	err := json.Unmarshal(data, &f)
	if err != nil {
		return nil, fmt.Errorf("Error parsing configuration schema: %s", err)
	}
	m, ok := f.(map[string]any)
	if !ok {
		return nil, fmt.Errorf("Configuration schema must be a JSON object")
	}
	for k := range m {
		if _, ok := allAttributes[k]; !ok {
			return nil, &UnknownAttributeError{Attribute: k}
		}
	}
	for k := range requiredAttributes {
		if _, ok := m[k]; !ok {
			return nil, &RequiredAttributeError{Attribute: k}
		}
	}
	return &m, nil
}
