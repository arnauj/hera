#include "Unreal/HeraHud.h"

#include "Core/Game.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FText ToText(const std::string& S) { return FText::FromString(FString(UTF8_TO_TCHAR(S.c_str()))); }

	const FSlateBrush* PanelBrush()
	{
		static const FSlateBrush* const Brush = new FSlateRoundedBoxBrush(FLinearColor(0.01f, 0.03f, 0.07f, 0.72f), 18.f);
		return Brush;
	}
	const FSlateBrush* DotBrush()
	{
		static const FSlateBrush* const Brush = new FSlateRoundedBoxBrush(FLinearColor::White, 14.f);
		return Brush;
	}

	TSharedRef<STextBlock> Label(int32 Size, const FLinearColor& Color, TFunction<FText()> Get, float WrapAt = 0.f)
	{
		return SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size))
			.ColorAndOpacity(FSlateColor(Color))
			.ShadowOffset(FVector2D(2.0, 2.0))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			.Justification(ETextJustify::Center)
			.WrapTextAt(WrapAt)
			.Text_Lambda([Get]() { return Get(); });
	}

	EVisibility Show(bool bVisible) { return bVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }

	// Fila de puntos: vida de Hera o del jefe.
	TSharedRef<SWidget> Dots(int32 Count, const FLinearColor& On, TFunction<int32()> Get)
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 i = 0; i < Count; i++)
		{
			Row->AddSlot().AutoWidth().Padding(4.f, 0.f)
			[
				SNew(SBox).WidthOverride(28.f).HeightOverride(28.f)
				[
					SNew(SImage).Image(DotBrush()).ColorAndOpacity_Lambda([Get, i, On]() { return FSlateColor(i < Get() ? On : FLinearColor(0.08f, 0.08f, 0.1f, 0.8f)); })
				]
			];
		}
		return Row;
	}
}

namespace
{
	// Marca de la brújula: se desplaza a los lados según el ángulo con la cámara.
	TSharedRef<SWidget> CompassMark(const hera::Game* G, int32 Index)
	{
		auto Get = [G, Index]() -> const hera::Mark* { return static_cast<size_t>(Index) < G->hud.marks.size() ? &G->hud.marks[static_cast<size_t>(Index)] : nullptr; };
		auto Tint = [Get]()
		{
			static const FLinearColor Colors[] = { FLinearColor(1.f, 0.68f, 0.12f), FLinearColor(1.f, 0.5f, 0.62f), FLinearColor(0.3f, 0.85f, 1.f), FLinearColor(1.f, 1.f, 1.f) };
			const hera::Mark* M = Get();
			return FSlateColor(M ? Colors[static_cast<int32>(M->kind)] : FLinearColor::White);
		};
		return SNew(SBox)
			.Padding_Lambda([Get]()
			{
				const hera::Mark* M = Get();
				// Un margen de 2X en un lado desplaza X el contenido centrado. Lo que queda detrás se pega al borde.
				const float X = M ? FMath::Clamp(M->ang / 1.6f, -1.f, 1.f) * 420.f : 0.f;
				return FMargin(FMath::Max(0.f, 2.f * X), 0.f, FMath::Max(0.f, -2.f * X), 0.f);
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[ SNew(SBox).WidthOverride(16.f).HeightOverride(16.f)[ SNew(SImage).Image(DotBrush()).ColorAndOpacity_Lambda(Tint) ] ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					.ColorAndOpacity_Lambda(Tint)
					.ShadowOffset(FVector2D(1.0, 1.0))
					.Justification(ETextJustify::Center)
					.Text_Lambda([Get]()
					{
						static const TCHAR* const Names[] = { TEXT("Hueso"), TEXT("Cachorro"), TEXT("Aro"), TEXT("Aldea") };
						const hera::Mark* M = Get();
						return M ? FText::FromString(FString::Printf(TEXT("%s\n%d m"), Names[static_cast<int32>(M->kind)], FMath::RoundToInt(M->dist))) : FText::GetEmpty();
					})
				]
			];
	}
}

TSharedRef<SWidget> MakeHeraHud(const hera::Game* G)
{
	const FLinearColor White(1.f, 1.f, 1.f), Gold(1.f, 0.68f, 0.12f), Red(1.f, 0.12f, 0.12f), Pink(1.f, 0.5f, 0.62f), Cookie(0.95f, 0.62f, 0.3f), Cyan(0.3f, 0.85f, 1.f);

	auto Playing = [G]() { return Show(!G->hud.title); };

	return SNew(SDPIScaler)
		.DPIScale_Lambda([]()
		{
			FVector2D Size(1920.0, 1080.0);
			if (GEngine && GEngine->GameViewport)
			{
				GEngine->GameViewport->GetViewportSize(Size);
			}
			return FMath::Max(0.3f, static_cast<float>(Size.Y / 1080.0));
		})
		[
			SNew(SOverlay)
			.Visibility(EVisibility::HitTestInvisible)

			// Vida
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(36.f)
			[
				SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(16.f, 12.f)).Visibility_Lambda(Playing)
				[
					Dots(4, Red, [G]() { return G->hud.hp; })
				]
			]

			// Coleccionables
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(36.f)
			[
				SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(20.f, 12.f)).Visibility_Lambda(Playing)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[ Label(24, Gold, [G]() { return FText::FromString(FString::Printf(TEXT("Huesos %d/8"), G->hud.bones)); }) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[ Label(20, Cookie, [G]() { return FText::FromString(FString::Printf(TEXT("Galletas %d/%d"), G->hud.biscuits, hera::Game::kGoalBiscuits)); }) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[ Label(20, Pink, [G]() { return FText::FromString(FString::Printf(TEXT("Cachorros %d/5"), G->hud.puppies)); }) ]
				]
			]

			// Contrarreloj y vida del jefe
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(36.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBox).Visibility_Lambda([G]() { return Show(G->hud.timer > 0.f); })
					[ Label(44, Cyan, [G]() { return FText::FromString(FString::Printf(TEXT("%.1f"), G->hud.timer)); }) ]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(18.f, 10.f)).Visibility_Lambda([G]() { return Show(G->hud.bossHp > 0); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[ Label(20, White, []() { return FText::FromString(TEXT("REY CANGREJO")); }) ]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
						[ Dots(3, Pink, [G]() { return G->hud.bossHp; }) ]
					]
				]
			]

			// Brújula y panel de vuelo
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0.f, 130.f, 0.f, 0.f))
			[
				SNew(SBox).WidthOverride(1000.f).Visibility_Lambda([G]() { return Show(G->hud.flying && !G->hud.paused && G->hud.bossHp <= 0); })
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Center)[ CompassMark(G, 3) ]
					+ SOverlay::Slot().HAlign(HAlign_Center)[ CompassMark(G, 2) ]
					+ SOverlay::Slot().HAlign(HAlign_Center)[ CompassMark(G, 1) ]
					+ SOverlay::Slot().HAlign(HAlign_Center)[ CompassMark(G, 0) ]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(36.f)
			[
				SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(20.f, 12.f)).Visibility_Lambda([G]() { return Show(G->hud.flying); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
					[ Label(20, White, [G]() { return FText::FromString(FString::Printf(TEXT("Altura %d m   %d km/h"), FMath::RoundToInt(G->hud.altitude), FMath::RoundToInt(G->hud.speed * 3.6f))); }) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 6.f, 0.f, 0.f)
					[ SNew(SBox).Visibility_Lambda([G]() { return Show(G->hud.wax < 0.99f); })[ Label(20, Red, [G]() { return FText::FromString(FString::Printf(TEXT("Cera %d%%"), FMath::RoundToInt(G->hud.wax * 100.f))); }) ] ]
				]
			]

			// Rótulo grande
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(80.f, 0.f, 80.f, 380.f))
			[
				SNew(SBox).Visibility_Lambda([G]() { return Show(!G->hud.title && !G->hud.banner.empty()); })
				[ Label(52, Gold, [G]() { return ToText(G->hud.banner); }, 1500.f) ]
			]

			// Carteles y diálogos
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, 70.f))
			[
				SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(30.f, 18.f)).Visibility_Lambda([G]() { return Show(!G->hud.title && !G->hud.message.empty()); })
				[
					SNew(SBox)
					[ Label(24, White, [G]() { return ToText(G->hud.message); }, 1100.f) ]
				]
			]

			// Portada
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox).Visibility_Lambda([G]() { return Show(G->hud.title); })
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[ Label(120, Gold, []() { return FText::FromString(TEXT("HERA")); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[ Label(44, White, []() { return FText::FromString(TEXT("y la Isla de los Huesos")); }) ]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 90.f, 0.f, 0.f)
				[ Label(28, White, []() { return FText::FromString(TEXT("Pulsa ESPACIO o A para empezar")); }) ]
			]

			// Pausa
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SBorder).BorderImage(PanelBrush()).Padding(FMargin(50.f, 36.f)).Visibility_Lambda([G]() { return Show(G->hud.paused); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[ Label(48, Gold, []() { return FText::FromString(TEXT("PAUSA")); }) ]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 20.f, 0.f, 0.f)
					[ Label(22, White, []() { return FText::FromString(TEXT("Espacio / A: saltar (otra vez en el aire y mantener: planear)\nMayús / RT: esprintar a cuatro patas\nCtrl / LT: agacharse, pisotón en el aire\nClic izq. / E / X: cola tornado\nClic der. / F / B: morder\n\nCon las alas de Ícaro, en el aire:\nEspacio / A: aletazo (mantener: planear más)\nCtrl / LT: picado, soltar para remontar\nMayús / RT: vuelo rápido\nR / LB: centrar cámara\n\nP / Start: seguir        Q / Y: salir")); }) ]
				]
			]
		];
}
