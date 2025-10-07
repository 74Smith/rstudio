package formatter

import (
	"time"
)

// Formatter defines the interface for output formatting
type Formatter interface {
	// Init initializes the formatter
	Init() error

	// WriteHeader writes the header section of the report
	WriteHeader(startTime time.Time)

	// WriteSection writes a section header
	WriteSection(title string)

	// WriteSubSection writes a subsection header
	WriteSubSection(title string)

	// WriteLine writes a line of text
	WriteLine(text string)

	// WriteLines writes multiple lines of text
	WriteLines(lines []string)

	// WriteKeyValue writes a key-value pair
	WriteKeyValue(key, value string)

	// WriteError writes an error message
	WriteError(err error)

	// WriteCommand writes a command execution result
	WriteCommand(command string, output string, err error)

	// WriteFooter writes the footer section of the report
	WriteFooter(endTime time.Time)

	// Finalize completes the report and cleans up
	Finalize() error
}
