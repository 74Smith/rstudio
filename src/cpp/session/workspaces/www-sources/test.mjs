import { exec } from 'child_process'

const runTests = async() => {
  const { outputRaw, errorOutput } = await new Promise(resolve => {
    exec('./node_modules/.bin/jest --ci --json', (err, stdout, stderr) => {
      // Pass along all output in real-time to see test progress
      process.stdout.write(stdout)
      if (stderr) {
        process.stderr.write(stderr)
      }
      
      resolve({ 
        outputRaw: stdout,
        errorOutput: stderr,
        error: err
      })
    })
  })

  if (!outputRaw) {
    process.stderr.write('\n\tjest did not output test information\n\n')
    if (errorOutput) {
      process.stderr.write(`Error output from Jest:\n${errorOutput}\n`)
    }
    process.exit(1)
  }

  try {
    // Show a divider to separate raw output from summary
    process.stdout.write('\n----- Test Summary -----\n')
    
    const output = JSON.parse(outputRaw)
    if (output.numFailedTestSuites || output.numFailedTests) {
      if (output.numFailedTestSuites) {
        process.stderr.write(`${output.numFailedTests} test${output.numFailedTest > 1 ? 's' : ''} failed and ${output.numFailedTestSuites > 1 ? 's' : ''} failed\n`)
        for (const result of output.testResults) {
          if (result.status.toLowerCase() === 'failed') {
            process.stderr.write(`\t- ${result.name}\n`)
          }
        }
      }
      if (output.numFailedTests) {
        process.stderr.write(`${output.numFailedTests} test${output.numFailedTest > 1 ? 's' : ''} failed and ${output.numFailedTestSuites > 1 ? 's' : ''} failed\n`)
        for (const result of output.testResults) {
          for (const assertion of result.assertionResults) {
            if (assertion.status.toLowerCase() === 'failed') {
              process.stderr.write(`\n\t- ${assertion.fullName}\n`)
              process.stderr.write(`\t\x1B[;31m${assertion.failureMessages.join('\n')}\x1B[;m\n`)
            }
          }
        }
      }
      process.exit(1)
    }
  } catch (err) {
    process.stderr.write('\n\tjest output was not JSON\n\n')
    process.exit(1)
  }

  process.stdout.write('\n\t\x1B[;32mall tests passed\x1B[;m\n\n')
  process.exit(0)
}

process.stdout.write('\nrunning homepage tests...\n')
runTests()
