from jinja2 import Environment, FileSystemLoader
import json

def padTo(inputString, desiredLength):
    if len(inputString) > desiredLength:
        return inputString
    else:
        return inputString.ljust(desiredLength)

def toJson(value, indent=None):
    return json.dumps(value, indent=indent)

def toResultJson(value, indent=None):
    if 'summary' in value:
        value.pop('summary')
    return json.dumps({"result": value}, indent=indent)

with open('workbench-api-openrpc.json', 'r') as file:
    api_data = json.load(file)

env = Environment(loader=FileSystemLoader('.'), autoescape=True)
# Add the padTo function as a filter
env.filters['padTo'] = padTo
env.filters['toJson'] = toJson
env.filters['toResultJson'] = toResultJson

template = env.get_template('methodTemplate.qmd.jinja')
schema_template = env.get_template('schemaTemplate.qmd.jinja')

all_rendered_content = "<!-- WARNING::: This file is generated - DO NOT EDIT - edit workbench-api-openrpc.json, run build.sh instead  -->\n\n"

for method in api_data.get("methods", []):
    # Render the template with the current method data
    rendered_content = template.render(method=method)
    # Concatenate the rendered content
    all_rendered_content += rendered_content + "\n\n"

all_rendered_content += "### Data types\n\nThese types are used in the Workbench API.\n\n"

for schema_name, schema in api_data.get("components", {}).get("schemas", {}).items():
    # Render the template with the current schema data
    rendered_content = schema_template.render(schema_name=schema_name, schema=schema)
    all_rendered_content += rendered_content + "\n\n"

print(all_rendered_content)
