#!/usr/bin/env bash
# Check that relative links in the repository's Markdown files resolve.
#
# The documentation set is the project's contract, and a link that points at a
# file which no longer exists is how a document starts lying. Anchors are
# stripped before resolution: they are checked by humans, not by this script.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

failures=0
checked=0

while IFS= read -r file; do
    while IFS= read -r target; do
        # Skip absolute URLs, mail links, and pure anchors.
        case "$target" in
            http://*|https://*|mailto:*|\#*) continue ;;
        esac
        path="${target%%#*}"
        [ -z "$path" ] && continue
        checked=$((checked + 1))
        resolved="$(dirname "$file")/$path"
        if [ ! -e "$resolved" ]; then
            echo "broken link: ${file} -> ${target}"
            failures=$((failures + 1))
        fi
    done < <(grep -oE '\]\([^)[:space:]]+\)' "$file" | sed -E 's/^\]\(//; s/\)$//' || true)
done < <(find . -name '*.md' \
    -not -path './.git/*' \
    -not -path './build/*' \
    -not -path '*/_deps/*' \
    -not -path '*/node_modules/*' | sort)

if [ "$failures" -ne 0 ]; then
    echo "${failures} broken link(s) across ${checked} checked"
    exit 1
fi

echo "all ${checked} relative links resolve"
