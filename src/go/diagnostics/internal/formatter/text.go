package formatter

import (
	"bufio"
	"fmt"
	"os"
	"strings"
	"time"
)

// TextFormatter formats output as plain text
type TextFormatter struct {
	file    *os.File
	writer  *bufio.Writer
	outPath string
}

// NewTextFormatter creates a new text formatter that writes to the specified file
func NewTextFormatter(outPath string) *TextFormatter {
	return &TextFormatter{
		outPath: outPath,
	}
}

// Init initializes the text formatter
func (f *TextFormatter) Init() error {
	file, err := os.Create(f.outPath)
	if err != nil {
		return fmt.Errorf("failed to create output file: %w", err)
	}
	f.file = file
	f.writer = bufio.NewWriter(file)
	return nil
}

// WriteHeader writes the header section of the report
func (f *TextFormatter) WriteHeader(startTime time.Time) {
	f.writer.WriteString("==============================================\n")
	f.writer.WriteString(fmt.Sprintf("Started diagnostics at %s\n", startTime.Format(time.RFC1123)))
	f.writer.WriteString("\n")

	// Write system info
	hostname, _ := os.Hostname()
	f.writer.WriteString(fmt.Sprintf("Hostname: %s\n", hostname))
	f.writer.WriteString("\n")
}

// WriteSection writes a section header
func (f *TextFormatter) WriteSection(title string) {
	f.writer.WriteString("\n")
	f.writer.WriteString("-------------------------------\n")
	f.writer.WriteString(title + "\n")
	f.writer.WriteString("-------------------------------\n")
	f.writer.WriteString("\n")
}

// WriteSubSection writes a subsection header
func (f *TextFormatter) WriteSubSection(title string) {
	f.writer.WriteString("\n")
	f.writer.WriteString("## " + title + "\n")
}

// WriteLine writes a line of text
func (f *TextFormatter) WriteLine(text string) {
	f.writer.WriteString(text + "\n")
}

// WriteLines writes multiple lines of text
func (f *TextFormatter) WriteLines(lines []string) {
	for _, line := range lines {
		f.writer.WriteString(line + "\n")
	}
}

// WriteKeyValue writes a key-value pair
func (f *TextFormatter) WriteKeyValue(key, value string) {
	f.writer.WriteString(fmt.Sprintf("%s: %s\n", key, value))
}

// WriteError writes an error message
func (f *TextFormatter) WriteError(err error) {
	f.writer.WriteString(fmt.Sprintf("ERROR: %s\n", err.Error()))
}

// WriteCommand writes a command execution result
func (f *TextFormatter) WriteCommand(command string, output string, err error) {
	f.writer.WriteString(fmt.Sprintf("$ %s\n", command))
	if err != nil {
		f.writer.WriteString(fmt.Sprintf("ERROR: %s\n", err.Error()))
	} else {
		// Indent output for better readability
		if output != "" {
			indented := indentString(output, "  ")
			f.writer.WriteString(indented)
			if !strings.HasSuffix(indented, "\n") {
				f.writer.WriteString("\n")
			}
		}
	}
}

// WriteFooter writes the footer section of the report
func (f *TextFormatter) WriteFooter(endTime time.Time) {
	f.writer.WriteString("\n")
	f.writer.WriteString(fmt.Sprintf("Finished diagnostics report at %s.\n", endTime.Format(time.RFC1123)))
}

// Finalize completes the report and cleans up
func (f *TextFormatter) Finalize() error {
	if err := f.writer.Flush(); err != nil {
		return err
	}
	return f.file.Close()
}

// indentString adds an indent to each line of a string
func indentString(s, indent string) string {
	var result strings.Builder
	scanner := bufio.NewScanner(strings.NewReader(s))
	for scanner.Scan() {
		result.WriteString(indent)
		result.WriteString(scanner.Text())
		result.WriteString("\n")
	}
	return result.String()
}
