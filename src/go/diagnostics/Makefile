# Makefile for local development
#
# Copyright (C) 2024 by Posit Software, PBC
#

.PHONY: build test clean vet lint fmt run all

# Variables
GO := go
BUILD_DIR := ./bin
BINARY_NAME := diagnostics

# Build the binary
build:
	mkdir -p $(BUILD_DIR)
	$(GO) build -trimpath -o $(BUILD_DIR)/$(BINARY_NAME) .

# Run tests
test:
	$(GO) test -cover -v ./...

# Run tests with race detector
test-race:
	$(GO) test -race -cover -v ./...

# Clean build artifacts
clean:
	$(GO) clean
	rm -rf $(BUILD_DIR)

# Run go vet
vet:
	$(GO) vet ./...

# Run golangci-lint if available
lint:
	@which golangci-lint > /dev/null && golangci-lint run ./... || echo "golangci-lint not found, skipping"

# Format code
fmt:
	$(GO) fmt ./...

# Run the application
run:
	$(GO) run .

# Install dependencies
deps:
	$(GO) mod tidy

# Build everything and run tests
all: clean deps fmt vet lint test build

# Default target
.DEFAULT_GOAL := build