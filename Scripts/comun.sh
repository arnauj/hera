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

STAMP="$ROOT/Content/Materials/M_Agua.uasset" # el último que genera el script
if [ ! -f "$STAMP" ] || [ "$ROOT/Scripts/generar_materiales.py" -nt "$STAMP" ]; then
	echo "Generando materiales..."
	"$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd" "$PROJECT" -run=pythonscript -script="$ROOT/Scripts/generar_materiales.py" -unattended -nosplash -stdout || true
	if [ ! -f "$STAMP" ]; then echo "No se han podido generar los materiales; revisa Saved/Logs/Hera.log" >&2; exit 1; fi
fi
