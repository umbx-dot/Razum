#!/usr/bin/env bash
set -u

source "$(dirname "$0")/environment.sh"
if ! command -v node > /dev/null; then
    echo "skip editor lookups: node is not installed"
    exit 0
fi
cd "$root" && export NODE_PATH="$root/tests/editor/stubs"
export RZC="${RZC:-$rzc}"
node tests/editor/test_extension.js tests/programs/const_enum.rz && node tests/editor/test_project_imports.js && node tests/editor/test_run.js
