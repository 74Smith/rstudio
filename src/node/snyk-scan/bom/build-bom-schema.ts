import { writeFileSync } from 'fs'
import { resolve as resolvePath } from 'path'
import { compile, JSONSchema } from 'json-schema-to-typescript'

function deleteKeys(matchKey: RegExp, matchValue: RegExp, obj: ReturnType<JSON['parse']>) {
  for (const key in obj) {
    const value = obj[key]
    if (typeof value === 'object') {
      deleteKeys(matchKey, matchValue, value)
      continue
    }

    if (matchKey.test(key) && matchValue.test(value)) {
      console.log(`removed key with value "${value}"`)
      delete obj[key]
    } 
  }
}

(async () => {
  const result = await fetch('https://cyclonedx.org/schema/bom-1.4.schema.json')

  let schema: JSONSchema | undefined
  try {
    schema = await result.json()
    
  } catch (err) {
    console.error('error parsing JSON from URL')
    console.error(err)
    process.exit(1)
  }

  try {
    if (!schema) { throw Error('schema is undefined') }

    // look for external refs and delete them manually, since the schema parser can't handle it,
    // and we don't actually need them for our purposes
    deleteKeys(/\$ref/, /^[^#]/, schema)

    const compiledSchema = await compile(schema, 'bom-schema')

    writeFileSync(resolvePath(__dirname, '../src/bom.schema.ts'), compiledSchema)

  } catch (err) {
    console.error('error compiling schema')
    console.error(err)
    process.exit(1)
  }


})()
