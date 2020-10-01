#!/usr/bin/env bash
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden != true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	COUNT=$(grep -l -w $line ../../docs/server/*.Rmd | wc -l)
	if [[ $COUNT -eq 0 ]]; then
		echo "server option $line MISSING IN DOCS, ADD OR MAKE IT HIDDEN"
	else
		FILES=$(grep -l -w $line ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "server option $line IN DOCS $FILES"
	fi
done <<< $SERVER_OPTIONS
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	COUNT=$(grep -l -w $line ../../docs/server/*.Rmd | wc -l)
	if [[ $COUNT -ne 0 ]]; then
		FILES=$(grep -l -w $line ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "server option $line IS HIDDEN, REMOVE FROM $FILES"
	else
		echo "server option $line IS HIDDEN"
	fi
done <<< $SERVER_OPTIONS
SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isDeprecated == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	COUNT=$(grep -l -w $line ../../docs/server/*.Rmd | wc -l)
	if [[ $COUNT -ne 0 ]]; then
		FILES=$(grep -l -w $line ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "server option $line IS DEPRECATED, REMOVE FROM $FILES"
	else
		echo "server option $line IS DEPRECATED, GONE"
	fi
done <<< $SERVER_OPTIONS

SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | if .memberName then .memberName|sub("_"; "") else (if .name|type=="object" then .name.constant else . end) end' | sort)
while IFS= read -r line; do
	COUNT=$(find ./ -name *.cpp -o -name *.hpp | grep -v '.gen' | xargs grep -w $line | wc -l)
	if [[ $COUNT -eq 0 ]]; then
		echo "server option $line NOT IN CODE, REMOVE"
	fi
done <<< $SERVER_OPTIONS

SERVER_OPTIONS=$(cat ./server/server-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | .name | if type=="object" then .value else . end' | sort)

SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden != true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	COUNT=$(grep -l -w $line ../../docs/server/*.Rmd | wc -l)
	if [[ $COUNT -eq 0 ]]; then
		echo "session option $line MISSING IN DOCS OR MAKE IT HIDDEN"
	else
		FILES=$(grep -l -w $line ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "session option $line IN DOCS $FILES"
	fi
done <<< $SESSION_OPTIONS
SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isHidden == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	COUNT=$(grep -l -w $line ../../docs/server/*.Rmd | wc -l)
	if [[ $COUNT -ne 0 ]]; then
		OTHER=$(echo "$SERVER_OPTIONS" | grep -l -w $line | wc -l)
		if [[ $OTHER -ne 0 ]]; then
			OTHER="BUT IN SERVER, LEAVE IN"
		else
			OTHER="REMOVE FROM"
		fi
		FILES=$(grep -l -w $line ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "session option $line IS HIDDEN, $OTHER $FILES"
	else
		echo "session option $line IS HIDDEN"
	fi
done <<< $SESSION_OPTIONS
SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | select(.isDeprecated == true) | .name | if type=="object" then .value else . end' | sort)
while IFS= read -r line; do
	COUNT=$(grep -l -w $line ../../docs/server/*.Rmd | wc -l)
	if [[ $COUNT -ne 0 ]]; then
		OTHER=$(echo "$SERVER_OPTIONS" | grep -l -w $line | wc -l)
		if [[ $OTHER -ne 0 ]]; then
			OTHER="BUT IN SERVER, LEAVE IN "
		else
			OTHER="REMOVE FROM"
		fi
		FILES=$(grep -l -w $line ../../docs/server/*.Rmd | cut -d':' -f 1 | tr '\n' ' ')
		echo "session option $line IS DEPRECATED, $OTHER $FILES"
	else
		echo "session option $line IS DEPRECATED, GONE"
	fi
done <<< $SESSION_OPTIONS

SESSION_OPTIONS=$(cat ./session/session-options*.json | jq -r '.options | keys[] as $k | .[$k] | flatten |  .[] | if .memberName then .memberName|sub("_"; "") else (if .name|type=="object" then .name.constant else . end) end' | sort)
while IFS= read -r line; do
	COUNT=$(find ./ -name *.cpp -o -name *.hpp | grep -v '.gen' | xargs grep -w $line | wc -l)
	if [[ $COUNT -eq 0 ]]; then
		echo "session option $line NOT IN CODE, REMOVE"
	fi
done <<< $SESSION_OPTIONS