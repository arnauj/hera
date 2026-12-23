// Puente entre el núcleo del juego (Core/) y Unreal: lee mandos, avanza la simulación y la dibuja.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "HeraPawn.generated.h"

namespace hera { class Game; struct Mesh; struct Input; }
class UAudioComponent;
class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInterface;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class USoundWaveProcedural;
class UVolumetricCloudComponent;
class SWidget;

UCLASS()
class AHeraPawn : public APawn
{
	GENERATED_BODY()

public:
	AHeraPawn();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UProceduralMeshComponent* MakeMesh(const hera::Mesh& Mesh, bool bShadow, bool bParticles = false);
	void UpdateMesh(UProceduralMeshComponent* Comp, const hera::Mesh& Mesh, bool bColors);
	void ReadInput(float DeltaSeconds, hera::Input& Out);
	void SyncScene();
	void FeedAudio();
	void SaveGame();
	FString SavePath() const;

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Materials;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> InstanceMeshes;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> DogMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> WingsMesh;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> ParticleMeshes;
	UPROPERTY() TObjectPtr<USoundWaveProcedural> Wave;
	UPROPERTY() TObjectPtr<UAudioComponent> Audio;

	TSharedPtr<hera::Game> Game; // TSharedPtr admite el tipo incompleto en el código generado por UHT
	TSharedPtr<SWidget> Hud;
	TArray<int16> AudioBuffer;

	// Se reutilizan entre fotogramas para no reservar memoria.
	TArray<FVector> Positions, Normals;
	TArray<FLinearColor> Colors;
};
