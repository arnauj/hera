#!/usr/bin/env bash
# Crea en Dist/ un juego independiente para Linux, que no necesita Unreal instalado.
source "$(dirname "${BASH_SOURCE[0]}")/comun.sh"
"$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$PROJECT" -noP4 -platform=Linux -clientconfig=Shipping -build -cook -stage -pak -archive -archivedirectory="$ROOT/Dist"
echo "Listo. Ejecuta: $(find "$ROOT/Dist" -maxdepth 3 -name 'Hera*.sh' | head -1)"
