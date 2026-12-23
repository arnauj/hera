# Localiza Unreal y prepara el proyecto. Lo incluyen jugar.sh y empaquetar.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT="$ROOT/Hera.uproject"

if [ -z "${UE_ROOT:-}" ]; then
	for d in "$HOME"/UnrealEngine* "$HOME"/Unreal* "$HOME"/unreal* "$HOME"/UE* "$HOME"/Linux_Unreal_Engine* /opt/unreal-engine* /opt/UnrealEngine*; do
		if [ -x "$d/Engine/Binaries/Linux/UnrealEditor" ]; then UE_ROOT="$d"; fi
	done
fi
if [ ! -x "${UE_ROOT:-}/Engine/Binaries/Linux/UnrealEditor" ]; then
	echo "No encuentro Unreal Engine 5. Descárgalo de https://www.unrealengine.com/linux, descomprímelo e indica la carpeta:" >&2
	echo "  UE_ROOT=/ruta/a/UnrealEngine $0" >&2
	exit 1
fi
echo "Unreal: $UE_ROOT"

"$UE_ROOT/Engine/Build/BatchFiles/Linux/Build.sh" HeraEditor Linux Development -Project="$PROJECT" -WaitMutex

MATERIALS="$ROOT/Content/Materials"
STAMP="$ROOT/Intermediate/hera_materiales.stamp"
GENERATOR="$ROOT/Scripts/generar_materiales.py"

materiales_completos() {
	local asset png
	for asset in Terreno Follaje Objeto Pelo Oro Brillo Agua Detalle Estela; do
		[ -s "$MATERIALS/M_$asset.uasset" ] || return 1
	done
	for asset in Suelo Objetos Fibras Detalles Luz Agua; do
		png="$ROOT/Texturas/T_$asset.png"
		[ -s "$png" ] && [ -s "$MATERIALS/T_$asset.uasset" ] || return 1
		[ ! "$png" -nt "$MATERIALS/T_$asset.uasset" ] || return 1
	done
}

if [ ! -f "$STAMP" ] || [ "$GENERATOR" -nt "$STAMP" ] || ! materiales_completos; then
	echo "Importando texturas y generando materiales..."
	rm -f "$STAMP"
	if ! "$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PROJECT" -run=pythonscript -script="$GENERATOR" -unattended -nosplash -stdout || ! materiales_completos; then
		echo "No se han podido generar los materiales. Revisa Saved/Logs/Hera.log" >&2
		exit 1
	fi
	touch "$STAMP"
fi
