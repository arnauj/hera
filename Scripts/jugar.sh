#!/usr/bin/env bash
# Compila lo necesario y arranca el juego. Los argumentos extra se pasan a Unreal (p. ej. -windowed -ResX=1280 -ResY=720).
source "$(dirname "${BASH_SOURCE[0]}")/comun.sh"
exec "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor" "$PROJECT" -game "$@"
