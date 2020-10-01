#!/usr/bin/env bash
# REPORTS THE USAGE OF SERVER AND SESSION OPTIONS, pairs with generate-options.R
###############################################################################
# We look in the documentation for 3 ways in which an option may be used:
# - A mention like `auth-none`
# - A command like `--auth-none`
# - A example of config file like:
# ```
# auth-none=1
# ```
# If none of these are present in the Rmd files, we warn for non-hidden, non-deprecated options.
#
# To see all options instead of just the ones being misused, run this script with the `ALL=1` variable.
###############################################################################

# Indicates whether a public server option (not deprecated or hidden) is present in the documentation
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden != true and .isDeprecated != true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	MENTION_COUNT=$(grep -l -w "\`$line\`" ../../docs/server/*.Rmd | wc -l)
	EXAMPLE_COUNT=$(grep -l -e "^\b$line\b" ../../docs/server/*.Rmd | wc -l)
	COMMAND_COUNT=$(grep -l -w "\-\-$line" ../../docs/server/*.Rmd | wc -l)
	if [[ $MENTION_COUNT -eq 0 && $EXAMPLE_COUNT -eq 0 && $COMMAND_COUNT -eq 0 ]]; then
		echo "server option $line MISSING IN DOCS, ADD IT TO DOCS, MAKE IT HIDDEN OR DEPRECATED"
	elif [[ ! -z $ALL ]]; then
		FILES=$(grep -l -w "$line" ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "server option $line IN DOCS $FILES, OK"
	fi
done <<< $SERVER_OPTIONS

# Indicates whether a hidden server option is errornously present in the documentation
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	MENTION_COUNT=$(grep -l -w "\`$line\`" ../../docs/server/*.Rmd | wc -l)
	EXAMPLE_COUNT=$(grep -l -e "^\b$line\b" ../../docs/server/*.Rmd | wc -l)
	COMMAND_COUNT=$(grep -l -w "\-\-$line" ../../docs/server/*.Rmd | wc -l)
	if [[ $MENTION_COUNT -ne 0 || $EXAMPLE_COUNT -ne 0 || $COMMAND_COUNT -ne 0 ]]; then
		FILES=$(grep -l -w "$line" ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "server option $line IS HIDDEN BUT SHOWN IN $FILES, MAKE IT VISIBLE OR REMOVE IT FROM DOCS"
	elif [[ ! -z $ALL ]]; then
		echo "server option $line IS HIDDEN AND NOT IN DOCS, OK"
	fi
done <<< $SERVER_OPTIONS

# Indicates whether a deprecated server option is errornously present in the documentation
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isDeprecated == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	MENTION_COUNT=$(grep -l -w "\`$line\`" ../../docs/server/*.Rmd | wc -l)
	EXAMPLE_COUNT=$(grep -l -e "^\b$line\b" ../../docs/server/*.Rmd | wc -l)
	COMMAND_COUNT=$(grep -l -w "\-\-$line" ../../docs/server/*.Rmd | wc -l)
	if [[ $MENTION_COUNT -ne 0 || $EXAMPLE_COUNT -ne 0 || $COMMAND_COUNT -ne 0 ]]; then
		FILES=$(grep -l -w "$line" ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "server option $line IS DEPRECATED BUT SHOWN IN $FILES, REMOVE DEPRECATION OR REMOVE IT FROM DOCS"
	elif [[ ! -z $ALL ]]; then
		echo "server option $line IS DEPRECATED AND NOT IN DOCS, OK"
	fi
done <<< $SERVER_OPTIONS

# Indicates whether a server option is not being used by the code
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | if .memberName then .memberName|sub("_"; "") else (if .name|type=="object" then .name.constant else . end) end' | sort)
while IFS= read -r line; do
	COUNT=$(find ./ -name *.cpp -o -name *.hpp | grep -v '.gen' | xargs grep -w $line | wc -l)
	if [[ $COUNT -eq 0 ]]; then
		echo "server option $line NOT IN CODE"
	fi
done <<< $SERVER_OPTIONS

SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | .name | if type=="object" then .value else . end' | sort)

# Indicates whether a public session option (not deprecated or hidden) is present in the documentation
SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden != true and .isDeprecated != true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	MENTION_COUNT=$(grep -l -w "\`$line\`" ../../docs/server/*.Rmd | wc -l)
	EXAMPLE_COUNT=$(grep -l -e "^\b$line\b" ../../docs/server/*.Rmd | wc -l)
	COMMAND_COUNT=$(grep -l -w "\-\-$line" ../../docs/server/*.Rmd | wc -l)
	if [[ $MENTION_COUNT -eq 0 && $EXAMPLE_COUNT -eq 0 && $COMMAND_COUNT -eq 0 ]]; then
		echo "session option $line MISSING IN DOCS OR MAKE IT HIDDEN"
	elif [[ ! -z $ALL ]]; then
		FILES=$(grep -l -w "$line" ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "session option $line IN DOCS $FILES, OK"
	fi
done <<< $SESSION_OPTIONS

# Indicates whether a hidden session option is errornously present in the documentation. A server option with the same name may be there instead.
SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	MENTION_COUNT=$(grep -l -w "\`$line\`" ../../docs/server/*.Rmd | wc -l)
	EXAMPLE_COUNT=$(grep -l -e "^\b$line\b" ../../docs/server/*.Rmd | wc -l)
	COMMAND_COUNT=$(grep -l -w "\-\-$line" ../../docs/server/*.Rmd | wc -l)
	if [[ $MENTION_COUNT -ne 0 || $EXAMPLE_COUNT -ne 0 || $COMMAND_COUNT -ne 0 ]]; then
		OTHER=$(echo "$SERVER_OPTIONS" | grep -l -w $line | wc -l)
		FILES=$(grep -l -w "$line" ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		if [[ $OTHER -eq 0 ]]; then
			echo "session option $line IS HIDDEN BUT SHOWN IN $FILES"
		elif [[ ! -z $ALL ]]; then
			echo "session option $line IS HIDDEN IN SESSION BUT ALSO IN SERVER, SHOWN IN $FILES, PLEASE CHECK"
		fi
	elif [[ ! -z $ALL ]]; then
		echo "session option $line IS HIDDEN AND NOT IN DOCS, OK"
	fi
done <<< $SESSION_OPTIONS

# Indicates whether a deprecated session option is errornously present in the documentation. A server option with the same name may be there instead.
SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isDeprecated == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	MENTION_COUNT=$(grep -l -w "\`$line\`" ../../docs/server/*.Rmd | wc -l)
	EXAMPLE_COUNT=$(grep -l -e "^\b$line\b" ../../docs/server/*.Rmd | wc -l)
	COMMAND_COUNT=$(grep -l -w "\-\-$line" ../../docs/server/*.Rmd | wc -l)
	if [[ $MENTION_COUNT -ne 0 || $EXAMPLE_COUNT -ne 0 || $COMMAND_COUNT -ne 0 ]]; then
		OTHER=$(echo "$SERVER_OPTIONS" | grep -l -w $line | wc -l)
		FILES=$(grep -l -w "$line" ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		if [[ $OTHER -eq 0 ]]; then
			echo "session option $line IS DEPRECATED BUT SHOWN IN $FILES"
		elif [[ ! -z $ALL ]]; then
			echo "session option $line IS DEPRECATED IN SESSION BUT ALSO IN SERVER, SHOWN IN $FILES, PLEASE CHECK"
		fi
	elif [[ ! -z $ALL ]]; then
		echo "session option $line IS DEPRECATED AND NOT IN DOCS, OK"
	fi
done <<< $SESSION_OPTIONS

# Indicates whether a session option is not being used by the code
SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | if .memberName then .memberName|sub("_"; "") else (if .name|type=="object" then .name.constant else . end) end' | sort)
while IFS= read -r line; do
	COUNT=$(find ./ -name *.cpp -o -name *.hpp | grep -v '.gen' | xargs grep -w $line | wc -l)
	if [[ $COUNT -eq 0 ]]; then
		echo "session option $line NOT IN CODE"
	fi
done <<< $SESSION_OPTIONS