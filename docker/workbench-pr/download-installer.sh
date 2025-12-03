#!/bin/bash
set -e

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "Usage: $0 <s3-bucket-name> <pr-number> [commit-hash]"
    exit 1
fi

BUCKET_NAME=$1
PR_NUMBER=$2
COMMIT_HASH=$3
S3_PATH="s3://${BUCKET_NAME}/PR-${PR_NUMBER}"

if [ -n "$COMMIT_HASH" ]; then
    echo "Searching for .deb file with commit hash ${COMMIT_HASH} in ${S3_PATH}/"

    DEB_FILE=$(aws s3 ls "${S3_PATH}/" --recursive | grep "\.deb$" | grep "${COMMIT_HASH}" | head -n1 | awk '{print $4}')

    if [ -z "$DEB_FILE" ]; then
        echo "Error: No .deb file found with commit hash ${COMMIT_HASH} in ${S3_PATH}/"
        exit 1
    fi
else
    echo "Searching for latest .deb file in ${S3_PATH}/"

    DEB_FILE=$(aws s3 ls "${S3_PATH}/" --recursive | grep "\.deb$" | sort -k1,2 -r | head -n1 | awk '{print $4}')

    if [ -z "$DEB_FILE" ]; then
        echo "Error: No .deb files found in ${S3_PATH}/"
        exit 1
    fi
fi

FILENAME=$(basename "$DEB_FILE")

echo "Downloading installer: ${FILENAME}"
aws s3 cp "s3://${BUCKET_NAME}/${DEB_FILE}" "./${FILENAME}"

echo "Successfully downloaded: ${FILENAME}"
