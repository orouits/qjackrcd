#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:?usage: release.sh <version> <build-dir> <source-dir>}"
BUILD_DIR="${2:?usage: release.sh <version> <build-dir> <source-dir>}"
SOURCE_DIR="${3:?usage: release.sh <version> <build-dir> <source-dir>}"

VERSION="${VERSION#v}"
TAG_NAME="v${VERSION}"

cd "$SOURCE_DIR"

CHANGELOG="CHANGELOG.md"
ARCHIVE_NAME="qjackrcd-${VERSION}-linux-amd64.tar.gz"
ARCHIVE_PATH="${SOURCE_DIR}/${ARCHIVE_NAME}"
BINARY="${BUILD_DIR}/qjackrcd"
DOC_INDEX="${BUILD_DIR}/html/index.html"

for cmd in git gh tar gzip awk; do
    if ! command -v "$cmd" >/dev/null 2>&1; then
        echo "error: required command not found: $cmd" >&2
        exit 1
    fi
done

if [[ ! -x "$BINARY" ]]; then
    echo "error: binary not found: $BINARY (build the project first)" >&2
    exit 1
fi

if [[ ! -f "$DOC_INDEX" ]]; then
    echo "error: documentation not found: $DOC_INDEX (build the doxy target first)" >&2
    exit 1
fi

if git rev-parse -q --verify "refs/tags/${TAG_NAME}" >/dev/null; then
    echo "error: git tag ${TAG_NAME} already exists" >&2
    exit 1
fi

if [[ -n "$(git status --porcelain --untracked-files=no | grep -v '^.. CHANGELOG\.md$' || true)" ]]; then
    echo "error: working tree has uncommitted changes (only CHANGELOG.md is allowed)" >&2
    git status --short >&2
    exit 1
fi

# Add release heading after the CHANGELOG title if not already present.
if [[ ! -f "$CHANGELOG" ]]; then
    printf '# CHANGELOG\n' > "$CHANGELOG"
fi
if ! grep -qxF "## Release ${TAG_NAME}" "$CHANGELOG"; then
    tmp_changelog="$(mktemp)"
    awk -v heading="## Release ${TAG_NAME}" '
        { print }
        !inserted && /^#[[:space:]]*CHANGELOG[[:space:]]*$/ {
            print ""
            print heading
            inserted = 1
        }
        END { if (!inserted) exit 1 }
    ' "$CHANGELOG" > "$tmp_changelog" || {
        rm -f "$tmp_changelog"
        echo "error: '# CHANGELOG' header not found in ${CHANGELOG}" >&2
        exit 1
    }
    mv "$tmp_changelog" "$CHANGELOG"
fi

# Extract release notes from the CHANGELOG section for this version.
NOTES_FILE="$(mktemp)"
trap 'rm -f "$NOTES_FILE"; rm -rf "${STAGE_DIR:-}"' EXIT
awk -v header="## Release ${TAG_NAME}" '
    $0 == header { found = 1; next }
    found && /^## Release / { exit }
    found { print }
' "$CHANGELOG" > "$NOTES_FILE"
if ! grep -q '[^[:space:]]' "$NOTES_FILE"; then
    printf 'Release %s\n' "$TAG_NAME" > "$NOTES_FILE"
fi

# Commit the CHANGELOG update.
git add "$CHANGELOG"
if ! git diff --cached --quiet; then
    git commit -m "Release ${TAG_NAME}" -- "$CHANGELOG"
fi

# Build archive containing the Linux binary.
STAGE_DIR="$(mktemp -d)"
ARCHIVE_DIR="qjackrcd-${VERSION}-linux-amd64"
mkdir -p "${STAGE_DIR}/${ARCHIVE_DIR}"
install -m 755 "$BINARY" "${STAGE_DIR}/${ARCHIVE_DIR}/qjackrcd"
rm -f "$ARCHIVE_PATH"
tar -C "$STAGE_DIR" -czf "$ARCHIVE_PATH" "$ARCHIVE_DIR"

# Tag and push.
git tag -a "${TAG_NAME}" -m "Release ${TAG_NAME}"
git push
git push origin "${TAG_NAME}"

# Create GitHub release with the archive asset.
gh release create "${TAG_NAME}" "$ARCHIVE_PATH" \
    --title "${TAG_NAME}" \
    --notes-file "$NOTES_FILE"

echo "Release ${TAG_NAME} created: ${ARCHIVE_PATH}"
