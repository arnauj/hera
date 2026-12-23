#include "Unreal/HeraPawn.h"

#include "Core/Game.h"
#include "Unreal/HeraHud.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Widgets/SWidget.h"

namespace
{
	FVector ToUE(const hera::V3& V) { return FVector(V.x, V.y, V.z); }
	FQuat ToUE(const hera::Quat& Q) { return FQuat(Q.x, Q.y, Q.z, Q.w); }

	// Mismo orden que hera::Mat. Los crea Scripts/generar_materiales.py.
	const TCHAR* const MaterialNames[] = { TEXT("M_Terreno"), TEXT("M_Follaje"), TEXT("M_Objeto"), TEXT("M_Pelo"), TEXT("M_Oro"), TEXT("M_Brillo"), TEXT("M_Agua"), TEXT("M_Detalle"), TEXT("M_Estela") };
	static_assert(UE_ARRAY_COUNT(MaterialNames) == static_cast<int32>(hera::Mat::COUNT), "Falta un material");
}

AHeraPawn::AHeraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camara"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
	Camera->SetFieldOfView(74.f);

	// Tarde tropical: sol bajo y cálido, atmósfera física, nubes volumétricas y niebla marina.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sol"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetUsingAbsoluteRotation(true);
	Sun->SetRelativeRotation(FRotator(-42.f, 38.f, 0.f));
	Sun->SetIntensity(9.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.93f, 0.82f));
	Sun->bAtmosphereSunLight = true;
	Sun->DynamicShadowDistanceMovableLight = 16000.f;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosfera"));
	Atmosphere->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("Cielo"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.15f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Niebla"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.006f);
	Fog->SetFogHeightFalloff(0.12f);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Nubes"));
	Clouds->SetupAttachment(RootComponent);
	// El componente ya trae el material de nubes del motor.

	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Revelado"));
	Post->SetupAttachment(RootComponent);
	Post->bUnbound = true;
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.55f;
	S.bOverride_AutoExposureMinBrightness = true; S.AutoExposureMinBrightness = 1.0f;
	S.bOverride_AutoExposureMaxBrightness = true; S.AutoExposureMaxBrightness = 3.0f; // EV100
	S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.12, 1.12, 1.12, 1.0);
	S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.25f;
	S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0.2f;

	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->SetupAttachment(RootComponent);
	Audio->bAutoActivate = false;
	Audio->bIsUISound = true;
	Audio->bAllowSpatialization = false;
}

FString AHeraPawn::SavePath() const
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("hera_partida.txt"));
}

void AHeraPawn::BeginPlay()
{
	Super::BeginPlay();

	for (const TCHAR* Name : MaterialNames)
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name));
		if (!M)
		{
			UE_LOG(LogTemp, Error, TEXT("Falta /Game/Materials/%s: ejecuta Scripts/jugar.sh, que genera los materiales."), Name);
			M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
		}
		Materials.Add(M);
	}

	FString Saved;
	FFileHelper::LoadFileToString(Saved, *SavePath());
	Game = MakeShared<hera::Game>();
	Game->init(std::string(TCHAR_TO_UTF8(*Saved)));

	for (const hera::Mesh& M : Game->world.meshes)
	{
		MakeMesh(M, M.shadow);
	}
	for (const hera::Instance& I : Game->instances)
	{
		InstanceMeshes.Add(MakeMesh(Game->library[static_cast<size_t>(I.mesh)], I.mesh != hera::LM_Shadow && I.mesh != hera::LM_Ring && I.mesh != hera::LM_Hoop && I.mesh != hera::LM_Thermal));
	}
	DogMesh = MakeMesh(Game->dog.mesh, true);
	WingsMesh = MakeMesh(Game->dog.wings, true);
	ParticleMeshes.Add(MakeMesh(Game->partSolid, false, true));
	ParticleMeshes.Add(MakeMesh(Game->partGlow, false, true));
	ParticleMeshes.Add(MakeMesh(Game->trail, false, true));

	Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(hera::Synth::kRate);
	Wave->NumChannels = 2;
	Wave->Duration = INDEFINITELY_LOOPING_DURATION;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	FeedAudio();
	Audio->SetSound(Wave);
	Audio->Play();

	if (GEngine && GEngine->GameViewport)
	{
		Hud = MakeHeraHud(Game.Get());
		GEngine->GameViewport->AddViewportWidgetContent(Hud.ToSharedRef(), 10);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	SyncScene();
}

void AHeraPawn::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hud.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Hud.ToSharedRef());
	}
	Hud.Reset(); // antes que Game: el widget lo consulta
	if (Audio)
	{
		Audio->Stop();
	}
	if (Game)
	{
		SaveGame();
	}
	Super::EndPlay(Reason);
}

void AHeraPawn::SaveGame()
{
	FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Game->save().c_str())), *SavePath());
}

UProceduralMeshComponent* AHeraPawn::MakeMesh(const hera::Mesh& Mesh, bool bShadow, bool bParticles)
{
	UProceduralMeshComponent* Comp = NewObject<UProceduralMeshComponent>(this);
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetUsingAbsoluteLocation(true);
	Comp->SetUsingAbsoluteRotation(true);
	Comp->SetUsingAbsoluteScale(true);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision); // las colisiones las resuelve el núcleo
	Comp->SetCastShadow(bShadow);
	Comp->SetupAttachment(RootComponent);
	Comp->RegisterComponent();

	const int32 Num = static_cast<int32>(Mesh.v.size());
	TArray<FVector> P, N;
	TArray<FVector2D> UV, HeightLayer, Weights;
	TArray<FLinearColor> C;
	TArray<FProcMeshTangent> T;
	TArray<int32> Tri;
	P.Reserve(Num); N.Reserve(Num); UV.Reserve(Num); C.Reserve(Num);
	HeightLayer.Reserve(Num); Weights.Reserve(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		const hera::Vtx& V = Mesh.v[static_cast<size_t>(i)];
		P.Add(ToUE(V.p));
		N.Add(ToUE(V.n));
		// Coordenadas locales en metros y pesos triplanares de la pose inicial.
		// UpdateMesh conserva los UV al animar. Las partículas nacen con tamaño cero.
		const hera::V3 Q = bParticles ? V.n * .05f : V.p * .01f;
		if (Mesh.mat == hera::Mat::Foliage && V.surface == hera::layer::Leaf)
		{
			// Cada hoja es un triángulo independiente, con la punta en el tercer vértice.
			static const FVector2D Blade[] = { {0, 0}, {1, 0}, {.5, 1} };
			UV.Add(Blade[i % 3]);
		}
		else
		{
			UV.Add(FVector2D(Q.x, Q.y));
		}
		HeightLayer.Add(FVector2D(Q.z, V.surface));
		Weights.Add(FVector2D(V.n.x * V.n.x, V.n.y * V.n.y));
		C.Add(FLinearColor(V.c.r, V.c.g, V.c.b, V.a));
	}
	Tri.Reserve(static_cast<int32>(Mesh.t.size()));
	for (size_t i = 0; i + 2 < Mesh.t.size(); i += 3)
	{
		// Unreal dibuja la cara cuyo producto vectorial apunta hacia dentro (sistema zurdo).
		Tri.Add(Mesh.t[i]);
		Tri.Add(Mesh.t[i + 2]);
		Tri.Add(Mesh.t[i + 1]);
	}
	Comp->CreateMeshSection_LinearColor(0, P, Tri, N, UV, HeightLayer, Weights, TArray<FVector2D>(), C, T, false);
	Comp->SetMaterial(0, Materials[static_cast<int32>(Mesh.mat)]);
	return Comp;
}

void AHeraPawn::UpdateMesh(UProceduralMeshComponent* Comp, const hera::Mesh& Mesh, bool bColors)
{
	const int32 Num = static_cast<int32>(Mesh.v.size());
	Positions.SetNumUninitialized(Num);
	Normals.SetNumUninitialized(Num);
	Colors.SetNumUninitialized(bColors ? Num : 0);
	for (int32 i = 0; i < Num; i++)
	{
		const hera::Vtx& V = Mesh.v[static_cast<size_t>(i)];
		Positions[i] = ToUE(V.p);
		Normals[i] = ToUE(V.n);
		if (bColors)
		{
			Colors[i] = FLinearColor(V.c.r, V.c.g, V.c.b, V.a);
		}
	}
	// Con la lista de colores vacía se conservan los que ya tenía la malla.
	Comp->UpdateMeshSection_LinearColor(0, Positions, Normals, TArray<FVector2D>(), Colors, TArray<FProcMeshTangent>());
}

void AHeraPawn::ReadInput(float DeltaSeconds, hera::Input& Out)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	auto Down = [PC](const FKey& Key) { return PC->IsInputKeyDown(Key); };
	auto Axis = [PC](const FKey& Key)
	{
		const float V = PC->GetInputAnalogKeyState(Key);
		return FMath::Abs(V) < 0.18f ? 0.f : (V - FMath::Sign(V) * 0.18f) / 0.82f;
	};

	Out.my = Axis(EKeys::Gamepad_LeftY) + (Down(EKeys::W) || Down(EKeys::Up) ? 1.f : 0.f) - (Down(EKeys::S) || Down(EKeys::Down) ? 1.f : 0.f);
	Out.mx = Axis(EKeys::Gamepad_LeftX) + (Down(EKeys::D) || Down(EKeys::Right) ? 1.f : 0.f) - (Down(EKeys::A) || Down(EKeys::Left) ? 1.f : 0.f);

	float MouseX = 0.f, MouseY = 0.f;
	PC->GetInputMouseDelta(MouseX, MouseY);
	Out.camYaw = MouseX * 0.045f + Axis(EKeys::Gamepad_RightX) * 2.8f * DeltaSeconds;
	Out.camPitch = -MouseY * 0.035f - Axis(EKeys::Gamepad_RightY) * 1.9f * DeltaSeconds;

	Out.jump = Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Bottom);
	Out.spin = Down(EKeys::LeftMouseButton) || Down(EKeys::E) || Down(EKeys::Gamepad_FaceButton_Left);
	Out.bite = Down(EKeys::RightMouseButton) || Down(EKeys::F) || Down(EKeys::Gamepad_FaceButton_Right);
	Out.sprint = Down(EKeys::LeftShift) || Down(EKeys::Gamepad_RightTrigger);
	Out.crouch = Down(EKeys::LeftControl) || Down(EKeys::C) || Down(EKeys::Gamepad_LeftTrigger);
	Out.center = Down(EKeys::R) || Down(EKeys::Gamepad_LeftShoulder);
	Out.start = Down(EKeys::P) || Down(EKeys::Escape) || Down(EKeys::Enter) || Down(EKeys::Gamepad_Special_Right);
}

void AHeraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Game)
	{
		return;
	}
	hera::Input In;
	ReadInput(DeltaSeconds, In);
	Game->step(DeltaSeconds, In);

	if (Game->wantsSave)
	{
		Game->wantsSave = false;
		SaveGame();
	}
	SyncScene();
	FeedAudio();

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && Game->hud.paused && (PC->IsInputKeyDown(EKeys::Q) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Top)))
	{
		UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
	}
}

void AHeraPawn::SyncScene()
{
	const hera::Player& P = Game->pl;
	const FVector Eye = ToUE(Game->camPos);
	const FVector Look = ToUE(Game->camLook);
	Camera->SetWorldLocationAndRotation(Eye, (Look - Eye).Rotation());
	Camera->SetFieldOfView(Game->fov);

	for (int32 i = 0; i < InstanceMeshes.Num(); i++)
	{
		const hera::Instance& I = Game->instances[static_cast<size_t>(i)];
		UProceduralMeshComponent* C = InstanceMeshes[i];
		if (C->GetVisibleFlag() != I.visible)
		{
			C->SetVisibility(I.visible);
		}
		if (I.visible)
		{
			C->SetWorldTransform(FTransform(ToUE(I.q), ToUE(I.p), ToUE(I.s)));
		}
	}

	UpdateMesh(DogMesh, Game->dog.mesh, false);
	DogMesh->SetWorldTransform(FTransform(FQuat(FVector::UpVector, P.yaw), ToUE(P.p)));
	const bool bBlink = P.invuln > 0.f && P.celebrate <= 0.f && FMath::Fmod(P.invuln, 0.16f) < 0.06f;
	DogMesh->SetVisibility(!bBlink);
	WingsMesh->SetVisibility(Game->wings && !bBlink);
	if (Game->wings)
	{
		UpdateMesh(WingsMesh, Game->dog.wings, false);
		WingsMesh->SetWorldTransform(DogMesh->GetComponentTransform());
	}

	UpdateMesh(ParticleMeshes[0], Game->partSolid, true);
	UpdateMesh(ParticleMeshes[1], Game->partGlow, true);
	UpdateMesh(ParticleMeshes[2], Game->trail, true);
}

void AHeraPawn::FeedAudio()
{
	// Mantiene unas décimas de segundo en cola: suficiente para no cortarse sin retrasar los efectos.
	const int32 Target = hera::Synth::kRate / 8 * 2 * static_cast<int32>(sizeof(int16));
	const int32 Missing = Target - Wave->GetAvailableAudioByteCount();
	const int32 Frames = Missing / (2 * static_cast<int32>(sizeof(int16)));
	if (Frames <= 0)
	{
		return;
	}
	AudioBuffer.SetNumUninitialized(Frames * 2);
	Game->synth.render(AudioBuffer.GetData(), Frames);
	Wave->QueueAudio(reinterpret_cast<const uint8*>(AudioBuffer.GetData()), AudioBuffer.Num() * static_cast<int32>(sizeof(int16)));
}
