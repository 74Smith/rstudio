from jinja2 import Environment, FileSystemLoader
import json

def padTo(inputString, desiredLength):
    if len(inputString) > desiredLength:
        return inputString
    else:
        return inputString.ljust(desiredLength)

# Load OpenRPC JSON data from a file
with open('workbench-api-openrpc.json', 'r') as file:
    api_data = json.load(file)

# Set up the Jinja environment and load the template
env = Environment(loader=FileSystemLoader('.'), autoescape=True)
# Add the padTo function as a filter
env.filters['padTo'] = padTo

template = env.get_template('methodTemplate.qmd.jinja')
schema_template = env.get_template('schemaTemplate.qmd.jinja')

# Initialize an empty string to hold all rendered content
all_rendered_content = "<!-- WARNING::: This file is generated - DO NOT EDIT - edit workbench-api-openrpc.json, run build.sh instead  -->\n\n"

# Loop through each method in the JSON file
for method in api_data.get("methods", []):
    # Render the template with the current method data
    rendered_content = template.render(method=method)
    # Concatenate the rendered content
    all_rendered_content += rendered_content + "\n\n"

all_rendered_content += "### Resources\n\n"

# Iterate over each schema in components.schemas
for schema_name, schema in api_data.get("components", {}).get("schemas", {}).items():
    # Render the template with the current schema data
    rendered_content = schema_template.render(schema_name=schema_name, schema=schema)
    all_rendered_content += rendered_content + "\n\n"

print(all_rendered_content)

# Save the concatenated rendered Markdown to a file
#with open('workbenchApiRef.qmd', 'w') as f:
#    f.write(all_rendered_content)

