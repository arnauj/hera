#!/usr/bin/env bash
# Compila el núcleo sin Unreal y lanza los bots en paralelo.
set -euo pipefail
cd "$(dirname "$0")"
OUT="${OUT:-../Intermediate/Tests}"; mkdir -p "$OUT"
CXX="${CXX:-$(command -v clang++ || command -v g++)}"
# Solo recompila lo que ha cambiado.
HDR=$(ls -t ../Source/Hera/Core/*.h | head -1)
for f in ../Source/Hera/Core/*.cpp test_core.cpp; do
	o="$OUT/$(basename "$f" .cpp).o"
	if [ ! "$o" -nt "$f" ] || [ ! "$o" -nt "$HDR" ]; then echo "$f"; fi
done | xargs -r -P "$(nproc)" -I{} sh -c '"$0" -std=c++20 -O2 -Wall -Wextra -Wshadow -Werror ${SAN:-} -I../Source/Hera/Core -c "$1" -o "$2/$(basename "$1" .cpp).o"' "$CXX" {} "$OUT"
"$CXX" ${SAN:-} "$OUT"/*.o -o "$OUT/test_core"
printf '%s\n' camino cumbre cielo laguna ruinas naufragio cachorros galletas jefe camara esprint pasos mordisco animacion vuelo partida caos mallas texturas | xargs -P "$(nproc)" -I{} "$OUT/test_core" {}
