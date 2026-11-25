#!/usr/bin/env bash
set -eu
version=$(cat "$(dirname "$0")/../VERSION")
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
printf '#define MAGIC_VERSION "%s"\n#define MAGIC_WINDOW_TITLE L"Neutron Screen Magic %s"\n#define MAGIC_FILE_VERSION %s,0\n' "$version" "$version" "${version//./,}"
