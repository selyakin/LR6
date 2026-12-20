#!/bin/sh
set -eu

# Qt Creator передаёт полный путь к результату сборки.
target=${1:-"$PWD/DataCenterGoQt"}
cd "$(dirname "$0")"
if ! command -v go >/dev/null 2>&1 || ! command -v g++ >/dev/null 2>&1 || ! command -v pkg-config >/dev/null 2>&1 || ! pkg-config --exists Qt6Widgets; then
    echo "Для сборки установи зависимости в Ubuntu" >&2
    echo "sudo apt install golang-go build-essential pkg-config qt6-base-dev" >&2
    exit 1
fi
CGO_ENABLED=1 go build -mod=vendor -trimpath -o "$target" .
