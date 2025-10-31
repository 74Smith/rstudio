package rpcsend

import (
	"strings"
	"testing"
)

func TestExtractJSONFromOutput(t *testing.T) {
	// Create test input with all log levels and JSON
	testInput := `2025-10-07T04:45:00.000Z [rpcsend] DEBUG This is a debug message
2025-10-07T04:45:00.001Z [rpcsend] INFO This is an info message
2025-10-07T04:45:00.002Z [rpcsend] WARNING This is a warning message
2025-10-07T04:45:00.003Z [rpcsend] ERROR This is an error message
{"result":{"success":true,"message":"This is the JSON output"}}`

	// Test verbosity level 0 (should include WARNING, ERROR and JSON, but not INFO or DEBUG)
	output0 := extractJSONFromOutput(testInput, 0)
	if strings.Contains(output0, "DEBUG") {
		t.Errorf("Level 0 output should not contain DEBUG logs, but it does: %s", output0)
	}
	if strings.Contains(output0, "INFO") {
		t.Errorf("Level 0 output should not contain INFO logs, but it does: %s", output0)
	}
	if !strings.Contains(output0, "WARNING") {
		t.Errorf("Level 0 output should contain WARNING logs, but it doesn't: %s", output0)
	}
	if !strings.Contains(output0, "ERROR") {
		t.Errorf("Level 0 output should contain ERROR logs, but it doesn't: %s", output0)
	}
	if !strings.Contains(output0, "result") {
		t.Errorf("Level 0 output should contain JSON, but it doesn't: %s", output0)
	}

	// Test verbosity level 1 (should include INFO, WARNING, ERROR and JSON, but not DEBUG)
	output1 := extractJSONFromOutput(testInput, 1)
	if strings.Contains(output1, "DEBUG") {
		t.Errorf("Level 1 output should not contain DEBUG logs, but it does: %s", output1)
	}
	if !strings.Contains(output1, "INFO") {
		t.Errorf("Level 1 output should contain INFO logs, but it doesn't: %s", output1)
	}
	if !strings.Contains(output1, "WARNING") {
		t.Errorf("Level 1 output should contain WARNING logs, but it doesn't: %s", output1)
	}
	if !strings.Contains(output1, "ERROR") {
		t.Errorf("Level 1 output should contain ERROR logs, but it doesn't: %s", output1)
	}
	if !strings.Contains(output1, "result") {
		t.Errorf("Level 1 output should contain JSON, but it doesn't: %s", output1)
	}

	// Test verbosity level 2 (should include all log levels and JSON)
	output2 := extractJSONFromOutput(testInput, 2)
	if !strings.Contains(output2, "DEBUG") {
		t.Errorf("Level 2 output should contain DEBUG logs, but it doesn't: %s", output2)
	}
	if !strings.Contains(output2, "INFO") {
		t.Errorf("Level 2 output should contain INFO logs, but it doesn't: %s", output2)
	}
	if !strings.Contains(output2, "WARNING") {
		t.Errorf("Level 2 output should contain WARNING logs, but it doesn't: %s", output2)
	}
	if !strings.Contains(output2, "ERROR") {
		t.Errorf("Level 2 output should contain ERROR logs, but it doesn't: %s", output2)
	}
	if !strings.Contains(output2, "result") {
		t.Errorf("Level 2 output should contain JSON, but it doesn't: %s", output2)
	}

	// Additional test: Make sure JSON with curly braces is preserved
	jsonWithCurlyBraces := `2025-10-07T04:45:00.000Z [rpcsend] DEBUG Debug message
{"result":{"nested":{"field":"value with { curly braces }"},"another":"value"}}`

	outputJsonTest := extractJSONFromOutput(jsonWithCurlyBraces, 0)
	if !strings.Contains(outputJsonTest, `"field":"value with { curly braces }"`) {
		t.Errorf("Output should preserve JSON with curly braces, but it doesn't: %s", outputJsonTest)
	}
}