#include "Unreal/HeraGameMode.h"
#include "Unreal/HeraPawn.h"

AHeraGameMode::AHeraGameMode()
{
	DefaultPawnClass = AHeraPawn::StaticClass();
	HUDClass = nullptr;
}
