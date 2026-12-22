#pragma once

#include "CoreMinimal.h"

namespace hera { class Game; }
class SWidget;

// Marcador en Slate. Consulta Game en cada fotograma; debe destruirse antes que él.
TSharedRef<SWidget> MakeHeraHud(const hera::Game* Game);
