// Ultimate Racing V2 - driving & race HUD (Canvas-based, resolution independent).

#include "UI/URHUD.h"
#include "UltimateRacingV2Pawn.h"
#include "Race/URRaceGameState.h"
#include "Race/URRaceTrack.h"
#include "Camera/URPlayerCameraManager.h"
#include "Vehicles/URVehicleCatalog.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "CanvasItem.h"
#include "RenderUtils.h"
#include "GameFramework/PlayerController.h"
#include "Core/URProfileSubsystem.h"
#include "Core/URChampionshipSubsystem.h"
#include "UltimateRacingV2PlayerController.h"
#include "Core/URCareer.h"
#include "Core/URStunts.h"
#include "World/URFreeRoamWorld.h"

namespace URHUDColors
{
	static const FLinearColor Accent(0.0f, 0.72f, 1.0f, 1.0f);
	static const FLinearColor Needle(1.0f, 0.45f, 0.05f, 1.0f);
	static const FLinearColor Text(0.95f, 0.95f, 0.95f, 1.0f);
	static const FLinearColor Dim(0.6f, 0.62f, 0.66f, 1.0f);
	static const FLinearColor Good(0.3f, 0.95f, 0.45f, 1.0f);
	static const FLinearColor Warn(1.0f, 0.75f, 0.1f, 1.0f);
	static const FLinearColor Bad(1.0f, 0.2f, 0.15f, 1.0f);
	static const FLinearColor Player(0.2f, 0.9f, 1.0f, 1.0f);
	static const FLinearColor Opponent(1.0f, 0.55f, 0.1f, 1.0f);
}

AURHUD::AURHUD()
{
}

void AURHUD::BeginPlay()
{
	Super::BeginPlay();

	SmallFont = GEngine->GetSmallFont();
	MediumFont = GEngine->GetMediumFont();
	LargeFont = GEngine->GetLargeFont();

	HelpHintEndTime = GetWorld()->GetTimeSeconds() + 10.0f;

	if (UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
	{
		CoinsHandle = Profile->OnCoinsChanged.AddUObject(this, &AURHUD::HandleCoinsChanged);
	}
}

void AURHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
	{
		Profile->OnCoinsChanged.Remove(CoinsHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AURHUD::HandleCoinsChanged(int32 NewBalance, int32 Delta)
{
	const float Now = GetWorld()->GetTimeSeconds();
	// stack quick successive pickups into one popup
	CoinPopupAmount = (Now < CoinPopupEndTime ? CoinPopupAmount : 0) + Delta;
	CoinPopupEndTime = Now + 2.5f;
}

void AURHUD::DrawCoins()
{
	const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
	if (!Profile)
	{
		return;
	}

	const float S = UIScale;
	const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
	const float Right = Canvas->ClipX - 40.0f * S;
	// below the race minimap when there is one (top right)
	const bool bMinimap = CachedTrack.IsValid() && GetWorld()->GetGameState<AURRaceGameState>() != nullptr;
	const float Top = bMinimap ? 326.0f * S : 30.0f * S;
	const FString Balance = FString::Printf(TEXT("%s"), *FText::AsNumber(Profile->GetCoins()).ToString());

	float W = 0.0f, H = 0.0f;
	GetTextSize(Balance, W, H, MediumFont, 1.3f * S);
	const float PanelW = W + 80.0f * S;
	DrawPanel(Right - PanelW, Top, PanelW, 54.0f * S, 0.5f);

	// coin icon
	const FVector2D IconCentre(Right - PanelW + 32.0f * S, Top + 27.0f * S);
	FCanvasNGonItem Coin(IconCentre, FVector2D(13.0f * S, 13.0f * S), 20, Gold);
	Canvas->DrawItem(Coin);
	DrawTextAligned(Balance, Gold, Right - 18.0f * S, Top + 27.0f * S, MediumFont, 1.3f * S, 1.0f, 0.5f);

	const float Now = GetWorld()->GetTimeSeconds();
	if (CoinPopupAmount != 0 && Now < CoinPopupEndTime)
	{
		FLinearColor PopupColor = CoinPopupAmount > 0 ? Gold : URHUDColors::Bad;
		PopupColor.A = FMath::Clamp((CoinPopupEndTime - Now) / 0.5f, 0.0f, 1.0f);
		const float Rise = (2.5f - (CoinPopupEndTime - Now)) * 14.0f * S;
		DrawTextAligned(FString::Printf(TEXT("%+d"), CoinPopupAmount), PopupColor, Right - 18.0f * S, Top + 80.0f * S - Rise, MediumFont, 1.4f * S, 1.0f, 0.5f);
	}
}

void AURHUD::ShowNotification(const FString& Message, float Duration)
{
	NotificationText = Message;
	NotificationEndTime = GetWorld()->GetTimeSeconds() + Duration;
}

void AURHUD::BindVehicle(AUltimateRacingV2Pawn* Vehicle)
{
	if (BoundVehicle.Get() == Vehicle)
	{
		return;
	}

	if (AUltimateRacingV2Pawn* Old = BoundVehicle.Get())
	{
		Old->OnNotification.Remove(NotificationHandle);
		Old->OnTrickLanded.Remove(TrickHandle);
	}
	NotificationHandle.Reset();
	TrickHandle.Reset();
	BoundVehicle = Vehicle;

	if (Vehicle)
	{
		NotificationHandle = Vehicle->OnNotification.AddWeakLambda(this, [this](const FString& Message) { ShowNotification(Message); });
		TrickHandle = Vehicle->OnTrickLanded.AddUObject(this, &AURHUD::HandleTrickLanded);
	}
}

void AURHUD::HandleTrickLanded(const FURTrickResult& Result)
{
	TrickText = FURStunts::Describe(Result);
	TrickScore = Result.Score;
	bTrickCrash = Result.bCrashed;
	TrickCoins = 0;
	TrickEndTime = GetWorld()->GetTimeSeconds() + 3.0f;
	if (Result.bCrashed)
	{
		return;
	}
	SessionStuntScore += Result.Score;
	SessionBestStunt = FMath::Max(SessionBestStunt, Result.Score);

	// free roam pays for stunts (races do not: the boost bar is the reward there)
	if (AURFreeRoamWorld::Find(this))
	{
		TrickCoins = FURStunts::CoinReward(Result);
		if (TrickCoins > 0)
		{
			if (UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
			{
				Profile->AddCoins(TrickCoins, TEXT("stunt"));
			}
		}
	}
}

void AURHUD::DrawStunts(const AUltimateRacingV2Pawn* Vehicle)
{
	const float S = UIScale;
	const float Now = GetWorld()->GetTimeSeconds();
	const float X = Canvas->ClipX * 0.5f;

	// live: air time and rotation while flying
	if (Vehicle && Vehicle->IsAirborne() && Vehicle->GetAirTime() > 0.35f)
	{
		const FVector Rot = Vehicle->GetAirRotationDegrees();
		FString Live = FString::Printf(TEXT("AIR  %.1f s"), Vehicle->GetAirTime());
		const float Biggest = FMath::Max3(FMath::Abs(Rot.X), FMath::Abs(Rot.Y), FMath::Abs(Rot.Z));
		if (Biggest > 90.0f)
		{
			Live += FString::Printf(TEXT("   %d°"), FMath::RoundToInt(Biggest / 10.0f) * 10);
		}
		DrawTextAligned(Live, URHUDColors::Accent, X, Canvas->ClipY * 0.26f, LargeFont, 1.6f * S, 0.5f, 0.5f);
	}

	// popup after landing
	if (Now < TrickEndTime && !TrickText.IsEmpty())
	{
		const float Age = 3.0f - (TrickEndTime - Now);
		const float Alpha = FMath::Clamp((TrickEndTime - Now) / 0.6f, 0.0f, 1.0f);
		const float Pop = 1.0f + 0.35f * FMath::Clamp(1.0f - Age / 0.25f, 0.0f, 1.0f);	// punch in
		FLinearColor Main = bTrickCrash ? URHUDColors::Bad : FLinearColor(1.0f, 0.78f, 0.15f, 1.0f);
		Main.A = Alpha;
		DrawTextAligned(TrickText, Main, X, Canvas->ClipY * 0.22f, LargeFont, 1.9f * S * Pop, 0.5f, 0.5f);
		if (!bTrickCrash && TrickScore > 0)
		{
			FLinearColor Sub = URHUDColors::Text;
			Sub.A = Alpha;
			FString Line = FString::Printf(TEXT("+%s"), *FText::AsNumber(TrickScore).ToString());
			if (TrickCoins > 0)
			{
				Line += FString::Printf(TEXT("    +%d COINS"), TrickCoins);
			}
			DrawTextAligned(Line, Sub, X, Canvas->ClipY * 0.22f + 52.0f * S, MediumFont, 1.5f * S, 0.5f, 0.5f);
		}
	}

	// free roam: running stunt total
	if (SessionStuntScore > 0 && AURFreeRoamWorld::Find(this))
	{
		DrawTextAligned(FString::Printf(TEXT("STUNTS  %s   BEST  %s"), *FText::AsNumber(SessionStuntScore).ToString(), *FText::AsNumber(SessionBestStunt).ToString()),
			URHUDColors::Dim, 40.0f * S, Canvas->ClipY - 40.0f * S, SmallFont, 1.2f * S, 0.0f, 1.0f);
	}
}

bool AURHUD::IsTouchLayout() const
{
	const AUltimateRacingV2PlayerController* PC = Cast<AUltimateRacingV2PlayerController>(PlayerOwner);
	return PC && PC->IsTouchMode() && GetOwningPawn() != nullptr;
}

void AURHUD::DrawTouchControls()
{
	const AUltimateRacingV2PlayerController* PC = Cast<AUltimateRacingV2PlayerController>(PlayerOwner);
	const AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(GetOwningPawn());
	if (!PC || !Vehicle)
	{
		return;
	}
	using EButton = AUltimateRacingV2PlayerController::ETouchButton;
	const FVector2D Viewport(Canvas->ClipX, Canvas->ClipY);
	for (int32 Index = 0; Index < static_cast<int32>(EButton::Count); ++Index)
	{
		const EButton Button = static_cast<EButton>(Index);
		const FBox2D Box = AUltimateRacingV2PlayerController::GetTouchButtonRect(Button, Viewport);
		const bool bDown = PC->IsTouchButtonDown(Button);
		FLinearColor Tint = URHUDColors::Accent;
		if (Button == EButton::Gas) { Tint = URHUDColors::Good; }
		else if (Button == EButton::Brake) { Tint = URHUDColors::Bad; }
		else if (Button == EButton::Nitro) { Tint = FLinearColor(0.2f, 0.75f, 1.0f); }
		const FVector2D Size = Box.GetSize();
		DrawRect(FLinearColor(0.01f, 0.012f, 0.02f, bDown ? 0.7f : 0.38f), Box.Min.X, Box.Min.Y, Size.X, Size.Y);
		if (bDown)
		{
			DrawRect(FLinearColor(Tint.R, Tint.G, Tint.B, 0.35f), Box.Min.X, Box.Min.Y, Size.X, Size.Y);
		}
		// outline
		const float T = FMath::Max(2.0f, 3.0f * UIScale);
		const FLinearColor Edge(Tint.R, Tint.G, Tint.B, bDown ? 1.0f : 0.7f);
		DrawRect(Edge, Box.Min.X, Box.Min.Y, Size.X, T);
		DrawRect(Edge, Box.Min.X, Box.Max.Y - T, Size.X, T);
		DrawRect(Edge, Box.Min.X, Box.Min.Y, T, Size.Y);
		DrawRect(Edge, Box.Max.X - T, Box.Min.Y, T, Size.Y);
		// nitro button fills up with the tank
		if (Button == EButton::Nitro)
		{
			const float Fill = Size.Y * FMath::Clamp(Vehicle->GetBoostAmount(), 0.0f, 1.0f);
			DrawRect(FLinearColor(Tint.R, Tint.G, Tint.B, 0.25f), Box.Min.X, Box.Max.Y - Fill, Size.X, Fill);
		}
		const bool bArrow = Button == EButton::Left || Button == EButton::Right;
		DrawTextAligned(AUltimateRacingV2PlayerController::GetTouchButtonLabel(Button), FLinearColor(1.0f, 1.0f, 1.0f, bDown ? 1.0f : 0.85f),
			Box.GetCenter().X, Box.GetCenter().Y, bArrow ? LargeFont : SmallFont, (bArrow ? 2.6f : 1.5f) * UIScale, 0.5f, 0.5f);
	}
}

void AURHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	UIScale = FMath::Max(Canvas->ClipY / 1080.0f, 0.5f);

	AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(GetOwningPawn());
	BindVehicle(Vehicle);

	const AURRaceGameState* RaceState = GetWorld()->GetGameState<AURRaceGameState>();

	if (Vehicle)
	{
		DrawSpeedometer(Vehicle);
		if (!IsTouchLayout())
		{
			DrawDrivingStatus(Vehicle);
		}
	}

	if (RaceState)
	{
		if (RaceState->Phase != EURRacePhase::Finished)
		{
			DrawNameplates(RaceState, Vehicle);
		}
		DrawRacePanel(RaceState, Vehicle);
		DrawMinimap(RaceState, Vehicle);
		DrawCountdown(RaceState);
		if (Vehicle && RaceState->Phase == EURRacePhase::Racing)
		{
			DrawWrongWay(Vehicle);
			DrawModeEvents(RaceState, Vehicle);
		}
		DrawResults(RaceState);
	}

	DrawStunts(Vehicle);
	DrawCoins();
	DrawNotification();

	if (IsTouchLayout())
	{
		DrawTouchControls();
	}
	else if (bShowHelp)
	{
		DrawHelp();
	}
	else if (GetWorld()->GetTimeSeconds() < HelpHintEndTime)
	{
		DrawTextAligned(TEXT("F1  CONTROLS"), URHUDColors::Dim, Canvas->ClipX * 0.5f, Canvas->ClipY - 30.0f * UIScale, SmallFont, 1.1f * UIScale, 0.5f, 1.0f);
	}
}

void AURHUD::DrawNameplates(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector ViewLocation = PC->PlayerCameraManager->GetCameraLocation();
	const FVector ViewForward = PC->PlayerCameraManager->GetCameraRotation().Vector();
	const float S = UIScale;

	for (TActorIterator<AUltimateRacingV2Pawn> It(GetWorld()); It; ++It)
	{
		const AUltimateRacingV2Pawn* Other = *It;
		if (Other == Vehicle)
		{
			continue;
		}
		const FURRacerState* Racer = RaceState->FindRacer(Other);
		if (!Racer || Racer->bEliminated)
		{
			continue;
		}

		const FVector Head = Other->GetActorLocation() + FVector(0, 0, 190.0f);
		const FVector ToCar = Head - ViewLocation;
		const float Distance = ToCar.Size();
		if (Distance > 9000.0f || Distance < 300.0f || FVector::DotProduct(ToCar / Distance, ViewForward) < 0.2f)
		{
			continue;
		}

		const FVector Screen = Canvas->Project(Head);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		// fade in close, fade out far
		const float Alpha = FMath::Clamp((9000.0f - Distance) / 3000.0f, 0.0f, 1.0f);
		const float TextScale = FMath::Lerp(1.0f, 0.75f, Distance / 9000.0f) * S;
		const FString Label = FString::Printf(TEXT("P%d  %s"), Racer->Position, *Racer->DisplayName.ToUpper());
		float W = 0.0f;
		float H = 0.0f;
		GetTextSize(Label, W, H, SmallFont, TextScale);
		const float PadX = 8.0f * S;
		const float PadY = 3.0f * S;

		DrawRect(FLinearColor(0.02f, 0.03f, 0.05f, 0.55f * Alpha), Screen.X - W * 0.5f - PadX, Screen.Y - H - PadY * 2.0f, W + PadX * 2.0f, H + PadY * 2.0f);
		const FLinearColor Accent = Racer->Position == 1 ? FLinearColor(1.0f, 0.78f, 0.15f, Alpha) : FLinearColor(0.2f, 0.75f, 1.0f, Alpha);
		DrawRect(Accent, Screen.X - W * 0.5f - PadX, Screen.Y - PadY * 0.6f, W + PadX * 2.0f, 2.0f * S);
		DrawText(Label, FLinearColor(1.0f, 1.0f, 1.0f, Alpha), Screen.X - W * 0.5f, Screen.Y - H - PadY, SmallFont, TextScale);
	}
}

// ------------------------------------------------------------------------------------------------
// drawing helpers
// ------------------------------------------------------------------------------------------------

void AURHUD::DrawArc(const FVector2D& Centre, float Radius, float StartDeg, float EndDeg, float Thickness, const FLinearColor& Color, int32 Segments)
{
	if (EndDeg <= StartDeg || Segments <= 0)
	{
		return;
	}
	const float Step = (EndDeg - StartDeg) / Segments;
	FVector2D Previous = Centre + Radius * FVector2D(FMath::Cos(FMath::DegreesToRadians(StartDeg)), FMath::Sin(FMath::DegreesToRadians(StartDeg)));
	for (int32 Index = 1; Index <= Segments; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(StartDeg + Step * Index);
		const FVector2D Point = Centre + Radius * FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
		Canvas->K2_DrawLine(Previous, Point, Thickness, Color);
		Previous = Point;
	}
}

void AURHUD::DrawPanel(float X, float Y, float W, float H, float Alpha)
{
	DrawRect(FLinearColor(0.01f, 0.012f, 0.02f, Alpha), X, Y, W, H);
	DrawRect(FLinearColor(URHUDColors::Accent.R, URHUDColors::Accent.G, URHUDColors::Accent.B, 0.9f), X, Y, 4.0f * UIScale, H);
}

void AURHUD::DrawTextAligned(const FString& Text, const FLinearColor& Color, float X, float Y, UFont* Font, float Scale, float HAlign, float VAlign)
{
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, Scale);
	DrawText(Text, Color, X - Width * HAlign, Y - Height * VAlign, Font, Scale);
}

// ------------------------------------------------------------------------------------------------
// vehicle
// ------------------------------------------------------------------------------------------------

void AURHUD::DrawSpeedometer(const AUltimateRacingV2Pawn* Vehicle)
{
	// with touch buttons in both bottom corners the dial moves to the bottom centre, a bit smaller
	const bool bTouch = IsTouchLayout();
	const float S = UIScale * (bTouch ? 0.62f : 1.0f);
	const float Radius = 165.0f * S;
	const FVector2D Centre = bTouch
		? FVector2D(Canvas->ClipX * 0.5f, Canvas->ClipY - 45.0f * S - Radius)
		: FVector2D(Canvas->ClipX - 70.0f * S - Radius, Canvas->ClipY - 60.0f * S - Radius);
	const bool bMetric = Vehicle->GetDrivingSettings().bMetricUnits;

	// dial background
	FCanvasNGonItem Background(Centre, FVector2D(Radius + 30.0f * S, Radius + 30.0f * S), 64, GWhiteTexture, FLinearColor(0.0f, 0.0f, 0.02f, 0.5f));
	Background.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Background);

	const float StartDeg = 135.0f;
	const float SweepDeg = 270.0f;

	const float Speed = Vehicle->GetSpeedKmh() * (bMetric ? 1.0f : 0.6214f);
	const float TopSpeed = Vehicle->GetTopSpeedKmh() * (bMetric ? 1.0f : 0.6214f);
	const float DialMax = FMath::Max(FMath::CeilToFloat((TopSpeed + 20.0f) / 40.0f) * 40.0f, 160.0f);
	const float SpeedFraction = FMath::Clamp(Speed / DialMax, 0.0f, 1.0f);

	// speed scale
	DrawArc(Centre, Radius, StartDeg, StartDeg + SweepDeg, 2.0f * S, FLinearColor(0.4f, 0.42f, 0.48f, 0.8f), 72);
	DrawArc(Centre, Radius - 4.0f * S, StartDeg, StartDeg + SweepDeg * SpeedFraction, 7.0f * S, URHUDColors::Accent, FMath::Max(2, FMath::CeilToInt(72 * SpeedFraction)));

	const float TickStep = DialMax > 300.0f ? 20.0f : 10.0f;
	const float LabelStep = DialMax > 300.0f ? 40.0f : 20.0f;
	for (float Value = 0.0f; Value <= DialMax + 0.1f; Value += TickStep)
	{
		const bool bMajor = FMath::IsNearlyZero(FMath::Fmod(Value, LabelStep));
		const float Angle = FMath::DegreesToRadians(StartDeg + SweepDeg * Value / DialMax);
		const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		const float Inner = Radius - (bMajor ? 20.0f : 11.0f) * S;
		Canvas->K2_DrawLine(Centre + Direction * Inner, Centre + Direction * (Radius - 1.0f), (bMajor ? 3.0f : 1.5f) * S, bMajor ? URHUDColors::Text : URHUDColors::Dim);
		if (bMajor)
		{
			const FVector2D LabelPos = Centre + Direction * (Radius - 40.0f * S);
			DrawTextAligned(FString::FromInt(FMath::RoundToInt(Value)), URHUDColors::Dim, LabelPos.X, LabelPos.Y, SmallFont, 1.0f * S, 0.5f, 0.5f);
		}
	}

	// RPM ring
	const float RpmRadius = Radius - 70.0f * S;
	const float MaxRPM = Vehicle->GetMaxEngineRPM();
	const float RpmFraction = FMath::Clamp(Vehicle->GetEngineRPM() / MaxRPM, 0.0f, 1.0f);
	const float Redline = 0.88f;
	DrawArc(Centre, RpmRadius, StartDeg, StartDeg + SweepDeg, 1.5f * S, FLinearColor(0.35f, 0.36f, 0.4f, 0.8f), 48);
	DrawArc(Centre, RpmRadius, StartDeg + SweepDeg * Redline, StartDeg + SweepDeg, 5.0f * S, FLinearColor(0.8f, 0.05f, 0.05f, 0.6f), 8);
	const FLinearColor RpmColor = RpmFraction > Redline ? URHUDColors::Bad : (RpmFraction > 0.75f ? URHUDColors::Warn : URHUDColors::Text);
	DrawArc(Centre, RpmRadius + 6.0f * S, StartDeg, StartDeg + SweepDeg * RpmFraction, 5.0f * S, RpmColor, FMath::Max(2, FMath::CeilToInt(48 * RpmFraction)));

	// needle
	const float NeedleAngle = FMath::DegreesToRadians(StartDeg + SweepDeg * SpeedFraction);
	const FVector2D NeedleDir(FMath::Cos(NeedleAngle), FMath::Sin(NeedleAngle));
	Canvas->K2_DrawLine(Centre + NeedleDir * 22.0f * S, Centre + NeedleDir * (Radius - 12.0f * S), 4.0f * S, URHUDColors::Needle);
	FCanvasNGonItem Hub(Centre, FVector2D(10.0f * S, 10.0f * S), 24, GWhiteTexture, URHUDColors::Needle);
	Canvas->DrawItem(Hub);

	// digital readouts
	DrawTextAligned(FString::Printf(TEXT("%d"), FMath::RoundToInt(Speed)), URHUDColors::Text, Centre.X, Centre.Y + 62.0f * S, LargeFont, 2.2f * S, 0.5f, 0.5f);
	DrawTextAligned(bMetric ? TEXT("KM/H") : TEXT("MPH"), URHUDColors::Dim, Centre.X, Centre.Y + 100.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);

	const int32 Gear = Vehicle->GetCurrentGear();
	const FString GearText = Gear < 0 ? TEXT("R") : (Gear == 0 ? TEXT("N") : FString::FromInt(Gear));
	DrawTextAligned(GearText, RpmFraction > Redline ? URHUDColors::Bad : URHUDColors::Text, Centre.X, Centre.Y - 52.0f * S, LargeFont, 2.0f * S, 0.5f, 0.5f);
	DrawTextAligned(Vehicle->GetDrivingSettings().bAutomaticTransmission ? TEXT("AUTO") : TEXT("MANUAL"), URHUDColors::Dim, Centre.X, Centre.Y - 18.0f * S, SmallFont, 1.0f * S, 0.5f, 0.5f);
	DrawTextAligned(FString::Printf(TEXT("%d RPM"), FMath::RoundToInt(Vehicle->GetEngineRPM() / 10.0f) * 10), URHUDColors::Dim, Centre.X, Centre.Y + 18.0f * S, SmallFont, 0.95f * S, 0.5f, 0.5f);

	// nitro gauge in the gap at the bottom of the dial (angles grow clockwise, 90 = straight down)
	const float Boost = Vehicle->GetBoostAmount();
	const bool bBoosting = Vehicle->IsBoosting();
	const float GapStart = 130.0f;
	const float GapEnd = 50.0f;
	const float BoostRadius = Radius + 14.0f * S;
	DrawArc(Centre, BoostRadius, GapEnd, GapStart, 9.0f * S, FLinearColor(0.15f, 0.16f, 0.2f, 0.8f), 16);
	if (Boost > 0.01f)
	{
		// fills from the left end of the gap towards the right
		const float FillStart = GapStart - (GapStart - GapEnd) * Boost;
		const float Pulse = bBoosting ? 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 25.0f) : 1.0f;
		const FLinearColor BoostColor = Boost >= 0.999f ? FLinearColor(1.0f, 0.55f, 0.1f, Pulse) : FLinearColor(0.15f * Pulse, 0.75f * Pulse, 1.0f, 1.0f);
		DrawArc(Centre, BoostRadius, FillStart, GapStart, 9.0f * S, BoostColor, FMath::Max(2, FMath::CeilToInt(16 * Boost)));
	}
	DrawTextAligned(bBoosting ? TEXT("BOOST!") : (Boost >= 0.999f ? TEXT("NITRO FULL") : TEXT("NITRO")), bBoosting ? URHUDColors::Needle : URHUDColors::Dim,
		Centre.X, Centre.Y + Radius + 38.0f * S, SmallFont, 1.0f * S, 0.5f, 0.5f);
}

void AURHUD::DrawDrivingStatus(const AUltimateRacingV2Pawn* Vehicle)
{
	const float S = UIScale;
	const FURDrivingSettings& Settings = Vehicle->GetDrivingSettings();
	const float X = 40.0f * S;
	const float W = 300.0f * S;
	const float H = 150.0f * S;
	const float Y = Canvas->ClipY - 40.0f * S - H;

	DrawPanel(X, Y, W, H);

	FString VehicleName = Vehicle->HasVehicleSpec() ? Vehicle->GetVehicleSpec().DisplayName : Vehicle->GetName();
	DrawText(VehicleName.ToUpper(), URHUDColors::Text, X + 16.0f * S, Y + 10.0f * S, MediumFont, 0.9f * S);

	auto Flag = [this, S](const FString& Label, bool bOn, float FX, float FY)
	{
		DrawText(Label, bOn ? URHUDColors::Good : URHUDColors::Dim, FX, FY, SmallFont, 1.1f * S);
	};

	const float Row1 = Y + 48.0f * S;
	const float Row2 = Y + 76.0f * S;
	Flag(Settings.DrivingModel == EURDrivingModel::Arcade ? TEXT("ARCADE") : TEXT("SIMULATION"), true, X + 16.0f * S, Row1);
	Flag(Settings.bAutomaticTransmission ? TEXT("AUTO") : TEXT("MANUAL"), true, X + 160.0f * S, Row1);
	Flag(Settings.bABS ? TEXT("ABS ON") : TEXT("ABS OFF"), Settings.bABS, X + 16.0f * S, Row2);
	Flag(Settings.bTractionControl ? TEXT("TC ON") : TEXT("TC OFF"), Settings.bTractionControl, X + 160.0f * S, Row2);

	FString CameraName;
	if (const AURPlayerCameraManager* CameraManager = PlayerOwner ? Cast<AURPlayerCameraManager>(PlayerOwner->PlayerCameraManager) : nullptr)
	{
		CameraName = AURPlayerCameraManager::GetCameraModeName(CameraManager->GetCameraMode());
	}
	DrawText(CameraName, URHUDColors::Dim, X + 16.0f * S, Y + 104.0f * S, SmallFont, 1.0f * S);

	// drift meter
	const float Slip = FMath::Abs(Vehicle->GetSlipAngleDeg());
	if (Slip > 12.0f && Vehicle->GetSpeedKmh() > 30.0f)
	{
		DrawTextAligned(FString::Printf(TEXT("DRIFT %d°"), FMath::RoundToInt(Slip)), URHUDColors::Warn, Canvas->ClipX * 0.5f, Canvas->ClipY - 120.0f * S, MediumFont, 1.3f * S, 0.5f, 0.5f);
	}
}

// ------------------------------------------------------------------------------------------------
// race
// ------------------------------------------------------------------------------------------------

void AURHUD::DrawRacePanel(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle)
{
	const FURRacerState* Racer = RaceState->FindRacer(Vehicle);
	if (!Racer)
	{
		return;
	}

	const float S = UIScale;
	const float X = 40.0f * S;
	const float Y = 40.0f * S;
	const float W = 340.0f * S;
	const float H = 214.0f * S;
	DrawPanel(X, Y, W, H);

	const float Now = static_cast<float>(RaceState->GetServerWorldTimeSeconds());
	const int32 NumRacers = RaceState->Racers.Num();

	DrawText(TEXT("POS"), URHUDColors::Dim, X + 18.0f * S, Y + 12.0f * S, SmallFont, 1.1f * S);
	DrawText(FString::Printf(TEXT("%d/%d"), FMath::Max(Racer->Position, 1), NumRacers), URHUDColors::Text, X + 18.0f * S, Y + 30.0f * S, LargeFont, 1.8f * S);

	const bool bPointToPoint = FURRaceRules::IsPointToPoint(RaceState->Mode);
	if (bPointToPoint)
	{
		// distance left instead of a lap counter
		const int32 Metres = FMath::Max(0, FMath::RoundToInt(Racer->RemainingDistance / 100.0f));
		const FString ToGo = Racer->bFinished ? TEXT("DONE") : (Metres >= 1000 ? FString::Printf(TEXT("%.1fkm"), Metres / 1000.0f) : FString::Printf(TEXT("%dm"), Metres));
		DrawText(TEXT("TO GO"), URHUDColors::Dim, X + 190.0f * S, Y + 12.0f * S, SmallFont, 1.1f * S);
		DrawText(ToGo, URHUDColors::Text, X + 190.0f * S, Y + 30.0f * S, LargeFont, 1.8f * S);
	}
	else
	{
		const int32 DisplayLap = FMath::Clamp(Racer->Lap, 1, RaceState->TotalLaps);
		DrawText(TEXT("LAP"), URHUDColors::Dim, X + 190.0f * S, Y + 12.0f * S, SmallFont, 1.1f * S);
		DrawText(FString::Printf(TEXT("%d/%d"), DisplayLap, RaceState->TotalLaps), URHUDColors::Text, X + 190.0f * S, Y + 30.0f * S, LargeFont, 1.8f * S);
	}

	float LapTime = 0.0f;
	if (RaceState->Phase == EURRacePhase::Racing && !Racer->bFinished)
	{
		LapTime = Now - Racer->LapStartTime;
	}

	const float RaceTime = Racer->bFinished ? Racer->FinishTime : RaceState->GetRaceTime();

	auto Row = [this, X, S](const TCHAR* Label, const FString& Value, float RowY, const FLinearColor& Color)
	{
		DrawText(Label, URHUDColors::Dim, X + 18.0f * S, RowY, SmallFont, 1.1f * S);
		DrawText(Value, Color, X + 120.0f * S, RowY - 3.0f * S, MediumFont, 1.0f * S);
	};

	Row(TEXT("RACE"), FURRaceRules::FormatTime(RaceTime), Y + 96.0f * S, URHUDColors::Text);
	if (bPointToPoint)
	{
		const float Covered = FMath::Max(0.0f, RaceState->RaceDistance - Racer->RemainingDistance);
		const float AvgKmh = RaceTime > 0.5f ? (Racer->bFinished ? RaceState->RaceDistance : Covered) / RaceTime * 0.036f : 0.0f;
		Row(TEXT("LENGTH"), FString::Printf(TEXT("%d m"), FMath::RoundToInt(RaceState->RaceDistance / 100.0f)), Y + 124.0f * S, URHUDColors::Text);
		Row(TEXT("AVG"), FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(AvgKmh)), Y + 152.0f * S, URHUDColors::Text);
		if (RaceState->Mode == EURRaceMode::Drag)
		{
			Row(TEXT("TRAP"), Racer->TrapSpeedKmh > 0.0f ? FString::Printf(TEXT("%.1f km/h"), Racer->TrapSpeedKmh) : FString(TEXT("-")), Y + 180.0f * S, URHUDColors::Good);
		}
		return;
	}
	Row(TEXT("LAP"), FURRaceRules::FormatTime(LapTime), Y + 124.0f * S, URHUDColors::Text);
	if (RaceState->Mode == EURRaceMode::Drift)
	{
		const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
		Row(TEXT("SCORE"), FString::FormatAsNumber(Racer->DriftScore), Y + 152.0f * S, Gold);
		Row(TEXT("BEST"), FURRaceRules::FormatTime(Racer->BestLap), Y + 180.0f * S, URHUDColors::Good);

		// live drift chain under the crosshair area
		if (Racer->DriftChain > 0)
		{
			const float CX = Canvas->ClipX * 0.5f;
			const float CY = Canvas->ClipY * 0.72f;
			DrawTextAligned(FString::Printf(TEXT("+%s"), *FString::FormatAsNumber(Racer->DriftChain)), Gold, CX, CY, LargeFont, 1.6f * S, 0.5f, 0.5f);
			DrawTextAligned(FString::Printf(TEXT("DRIFT  x%.1f"), Racer->DriftMultiplier), URHUDColors::Warn, CX, CY + 44.0f * S, MediumFont, 1.0f * S, 0.5f, 0.5f);
		}
	}
	else if (RaceState->Mode == EURRaceMode::SpeedTrap)
	{
		const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
		Row(TEXT("CAMERAS"), FString::Printf(TEXT("%s km/h"), *FString::FormatAsNumber(FMath::RoundToInt(Racer->SpeedTrapTotal))), Y + 152.0f * S, Gold);
		Row(TEXT("LAST CAM"), Racer->LastCameraKmh > 0.0f ? FString::Printf(TEXT("%.0f km/h"), Racer->LastCameraKmh) : FString(TEXT("-")), Y + 180.0f * S, URHUDColors::Text);
	}
	else
	{
		Row(TEXT("BEST"), FURRaceRules::FormatTime(Racer->BestLap), Y + 152.0f * S, URHUDColors::Good);
		Row(TEXT("LAST"), FURRaceRules::FormatTime(Racer->LastLap), Y + 180.0f * S, URHUDColors::Text);
	}

	if (Racer->bEliminated)
	{
		DrawTextAligned(TEXT("ELIMINATED"), URHUDColors::Bad, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.3f, LargeFont, 2.4f * S, 0.5f, 0.5f);
	}
}

void AURHUD::DrawStar(const FVector2D& Centre, float Radius, const FLinearColor& Color, bool bFilled)
{
	FVector2D Points[10];
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const float Angle = FMath::DegreesToRadians(-90.0f + Index * 36.0f);
		const float R = (Index % 2 == 0) ? Radius : Radius * 0.45f;
		Points[Index] = Centre + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * R;
	}
	for (int32 Index = 0; Index < 10; ++Index)
	{
		const FVector2D& A = Points[Index];
		const FVector2D& B = Points[(Index + 1) % 10];
		if (bFilled)
		{
			FCanvasTriangleItem Tri(Centre, A, B, GWhiteTexture);
			Tri.SetColor(Color);
			Tri.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Tri);
		}
		else
		{
			Canvas->K2_DrawLine(A, B, FMath::Max(1.5f, Radius * 0.12f), Color);
		}
	}
}

void AURHUD::DrawModeEvents(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle)
{
	const FURRacerState* Racer = RaceState->FindRacer(Vehicle);
	if (!Racer || Racer->bFinished)
	{
		return;
	}
	const float S = UIScale;
	const float CX = Canvas->ClipX * 0.5f;
	const float Now = static_cast<float>(RaceState->GetServerWorldTimeSeconds());
	const float SinceGate = Now - Racer->LastGateEventTime;
	const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);

	if (RaceState->Mode == EURRaceMode::Checkpoint)
	{
		// big clock at the top; red and pulsing in the last five seconds
		const float Left = Racer->TimeLeft;
		const bool bLow = Left < 5.0f;
		const float Pulse = bLow ? 1.0f + 0.12f * FMath::Abs(FMath::Sin(Now * 6.0f)) : 1.0f;
		DrawPanel(CX - 150.0f * S, 30.0f * S, 300.0f * S, 96.0f * S, 0.5f);
		DrawTextAligned(TEXT("TIME LEFT"), URHUDColors::Dim, CX, 46.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		DrawTextAligned(FString::Printf(TEXT("%.1f"), Left), bLow ? URHUDColors::Bad : URHUDColors::Text, CX, 88.0f * S, LargeFont, 2.0f * S * Pulse, 0.5f, 0.5f);
		if (SinceGate >= 0.0f && SinceGate < 1.5f && Racer->LastTimeBonus > 0.0f)
		{
			FLinearColor Color = URHUDColors::Good;
			Color.A = FMath::Clamp((1.5f - SinceGate) / 0.5f, 0.0f, 1.0f);
			DrawTextAligned(FString::Printf(TEXT("+%.1f s"), Racer->LastTimeBonus), Color, CX + 170.0f * S, 88.0f * S - SinceGate * 20.0f * S, MediumFont, 1.4f * S, 0.0f, 0.5f);
		}
	}
	else if (RaceState->Mode == EURRaceMode::SpeedTrap && SinceGate >= 0.0f && SinceGate < 1.8f && Racer->LastCameraKmh > 0.0f)
	{
		FLinearColor Color = Gold;
		Color.A = FMath::Clamp((1.8f - SinceGate) / 0.5f, 0.0f, 1.0f);
		FLinearColor Label = URHUDColors::Text;
		Label.A = Color.A;
		const float CY = Canvas->ClipY * 0.25f;
		DrawTextAligned(TEXT("SPEED CAMERA"), Label, CX, CY - 34.0f * S, MediumFont, 1.0f * S, 0.5f, 0.5f);
		DrawTextAligned(FString::Printf(TEXT("%.0f KM/H"), Racer->LastCameraKmh), Color, CX, CY + 8.0f * S, LargeFont, 2.0f * S, 0.5f, 0.5f);
	}
}

float AURHUD::DrawCareerResult(const AURRaceGameState* RaceState, float X, float Y, bool bMeasureOnly)
{
	const AUltimateRacingV2PlayerController* PC = Cast<AUltimateRacingV2PlayerController>(GetOwningPlayerController());
	const FURCareerEvent* Event = FURCareer::FindEvent(RaceState->CareerEventId);
	if (!PC || !PC->HasCareerResult() || !Event)
	{
		return 0.0f;
	}
	const FURCareerRunResult& Result = PC->GetLastCareerResult();
	const float S = UIScale;
	const float Height = (Result.UnlockedChapter.IsEmpty() ? 96.0f : 126.0f) * S;
	if (bMeasureOnly)
	{
		return Height;
	}

	const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
	const FLinearColor Empty(0.35f, 0.36f, 0.4f, 1.0f);
	DrawText(FString::Printf(TEXT("%s  -  %s"), *Event->Name.ToUpper(), *Result.Achieved), URHUDColors::Text, X, Y + 6.0f * S, MediumFont, 1.0f * S);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		DrawStar(FVector2D(X + 22.0f * S + Index * 50.0f * S, Y + 60.0f * S), 20.0f * S, Index < Result.Stars ? Gold : Empty, Index < Result.Stars);
	}
	FString Line;
	if (Result.Stars == 0)
	{
		Line = FString::Printf(TEXT("No star yet  -  next: %s"), *FURCareer::DescribeThreshold(*Event, 0));
	}
	else if (Result.Stars > Result.PreviousBest)
	{
		Line = FString::Printf(TEXT("NEW BEST  +%d COINS"), Result.Bonus);
	}
	else
	{
		Line = FString::Printf(TEXT("Best stays at %d star%s"), Result.PreviousBest, Result.PreviousBest == 1 ? TEXT("") : TEXT("s"));
	}
	if (Result.Stars > 0 && Result.Stars < 3)
	{
		Line += FString::Printf(TEXT("  -  next star: %s"), *FURCareer::DescribeThreshold(*Event, Result.Stars));
	}
	DrawText(Line, Result.Stars > Result.PreviousBest ? Gold : URHUDColors::Dim, X + 180.0f * S, Y + 48.0f * S, MediumFont, 0.95f * S);
	if (!Result.UnlockedChapter.IsEmpty())
	{
		DrawText(FString::Printf(TEXT("CHAPTER UNLOCKED:  %s"), *Result.UnlockedChapter), URHUDColors::Good, X, Y + 92.0f * S, MediumFont, 1.0f * S);
	}
	return Height;
}

FString AURHUD::GetModeLabel(const AURRaceGameState* RaceState)
{
	FString Label = StaticEnum<EURRaceMode>()->GetDisplayNameTextByValue(static_cast<int64>(RaceState->Mode)).ToString().ToUpper();
	if (RaceState->ChampionshipRounds > 0)
	{
		Label = FString::Printf(TEXT("CHAMPIONSHIP  ROUND %d/%d"), RaceState->ChampionshipRound, RaceState->ChampionshipRounds);
	}
	else if (!RaceState->CareerEventId.IsNone())
	{
		Label = (FURCareer::FindChapterOf(RaceState->CareerEventId) >= 0 ? TEXT("CAREER ") : TEXT("MISSION ")) + Label;
	}
	return Label;
}

void AURHUD::DrawCountdown(const AURRaceGameState* RaceState)
{
	const float S = UIScale;
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.32f;

	if (RaceState->Phase == EURRacePhase::Countdown)
	{
		const float Remaining = RaceState->GetCountdownRemaining();
		DrawTextAligned(RaceState->TrackName.ToUpper(), URHUDColors::Text, CX, CY - 120.0f * S, MediumFont, 1.4f * S, 0.5f, 0.5f);
		const FString Length = RaceState->Mode == EURRaceMode::Drag ? FString(TEXT("QUARTER MILE (402 M)"))
			: (RaceState->Mode == EURRaceMode::Sprint ? FString::Printf(TEXT("%.1f KM TO THE FINISH"), RaceState->RaceDistance / 100000.0f)
			: FString::Printf(TEXT("%d LAPS"), RaceState->TotalLaps));
		DrawTextAligned(FString::Printf(TEXT("%s  -  %s"), *GetModeLabel(RaceState), *Length), URHUDColors::Dim, CX, CY - 85.0f * S, SmallFont, 1.3f * S, 0.5f, 0.5f);
		if (RaceState->Mode == EURRaceMode::Sprint)
		{
			DrawTextAligned(TEXT("ONE RUN, NO LAPS  -  FIRST TO THE CHEQUERED GANTRY WINS"), URHUDColors::Warn, CX, CY + 90.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		}
		else if (RaceState->Mode == EURRaceMode::Drag)
		{
			DrawTextAligned(TEXT("FLOOR IT ON GREEN  -  KEEP IT STRAIGHT  -  BRAKE AFTER THE GANTRY"), URHUDColors::Warn, CX, CY + 90.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		}
		else if (RaceState->Mode == EURRaceMode::Drift)
		{
			DrawTextAligned(TEXT("SLIDE AT SPEED TO SCORE  -  LONGER DRIFTS RAISE THE MULTIPLIER  -  CRASHING LOSES THE CHAIN"), URHUDColors::Warn, CX, CY + 90.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		}
		else if (RaceState->Mode == EURRaceMode::Elimination)
		{
			DrawTextAligned(TEXT("LAST PLACE IS KNOCKED OUT EVERY LAP"), URHUDColors::Warn, CX, CY + 90.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		}
		else if (RaceState->Mode == EURRaceMode::SpeedTrap)
		{
			DrawTextAligned(TEXT("EVERY GATE IS A SPEED CAMERA  -  HIGHEST CAMERA TOTAL WINS, NOT THE FIRST ACROSS THE LINE"), URHUDColors::Warn, CX, CY + 90.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		}
		else if (RaceState->Mode == EURRaceMode::Checkpoint)
		{
			DrawTextAligned(TEXT("THE CLOCK RUNS DOWN  -  EVERY GATE ADDS TIME  -  REACH THE FLAG BEFORE ZERO"), URHUDColors::Warn, CX, CY + 90.0f * S, SmallFont, 1.1f * S, 0.5f, 0.5f);
		}

		// career event / mission: name and the star targets
		if (const FURCareerEvent* Event = FURCareer::FindEvent(RaceState->CareerEventId))
		{
			const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
			DrawTextAligned(Event->Name.ToUpper(), Gold, CX, CY - 160.0f * S, MediumFont, 1.5f * S, 0.5f, 0.5f);
			float TargetY = CY + 130.0f * S;
			for (int32 Star = 0; Star < 3; ++Star)
			{
				for (int32 Index = 0; Index <= Star; ++Index)
				{
					DrawStar(FVector2D(CX - 250.0f * S + Index * 24.0f * S, TargetY), 10.0f * S, Gold, true);
				}
				DrawTextAligned(FURCareer::DescribeThreshold(*Event, Star), URHUDColors::Text, CX - 160.0f * S, TargetY, SmallFont, 1.2f * S, 0.0f, 0.5f);
				TargetY += 30.0f * S;
			}
		}

		if (Remaining > 3.0f)
		{
			DrawTextAligned(TEXT("GET READY"), URHUDColors::Warn, CX, CY, LargeFont, 2.5f * S, 0.5f, 0.5f);
		}
		else
		{
			const int32 Number = FMath::Max(1, FMath::CeilToInt(Remaining));
			const float Pulse = 1.0f + 0.25f * FMath::Frac(Remaining);
			DrawTextAligned(FString::FromInt(Number), Number == 1 ? URHUDColors::Warn : URHUDColors::Bad, CX, CY, LargeFont, 5.0f * S * Pulse, 0.5f, 0.5f);
		}
	}
	else if (RaceState->Phase == EURRacePhase::Racing && RaceState->GetRaceTime() < 1.2f)
	{
		DrawTextAligned(TEXT("GO!"), URHUDColors::Good, CX, CY, LargeFont, 5.5f * S, 0.5f, 0.5f);
	}
}

void AURHUD::DrawMinimap(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle)
{
	if (!CachedTrack.IsValid())
	{
		CachedTrack = AURRaceTrack::FindTrack(this);
	}
	const AURRaceTrack* Track = CachedTrack.Get();
	if (!Track || Track->GetMinimapPoints().Num() < 2)
	{
		return;
	}

	const float S = UIScale;
	const float Size = 270.0f * S;
	const float X = Canvas->ClipX - 40.0f * S - Size;
	const float Y = 40.0f * S;
	DrawPanel(X, Y, Size, Size, 0.45f);

	const TArray<FVector2D>& Points = Track->GetMinimapPoints();
	FBox2D Bounds(ForceInit);
	for (const FVector2D& Point : Points)
	{
		Bounds += Point;
	}
	const float Range = FMath::Max(Bounds.GetSize().X, Bounds.GetSize().Y) * 1.1f;
	const FVector2D Mid = Bounds.GetCenter();
	const float Inner = Size - 30.0f * S;

	// top-down: world +X is up, +Y is right
	auto ToScreen = [&](const FVector2D& World)
	{
		return FVector2D(X + Size * 0.5f + (World.Y - Mid.Y) / Range * Inner, Y + Size * 0.5f - (World.X - Mid.X) / Range * Inner);
	};

	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		Canvas->K2_DrawLine(ToScreen(Points[Index - 1]), ToScreen(Points[Index]), 4.0f * S, FLinearColor(0.85f, 0.87f, 0.9f, 0.85f));
	}

	// start line
	const FVector2D Start = ToScreen(Points[0]);
	DrawRect(URHUDColors::Text, Start.X - 4.0f * S, Start.Y - 4.0f * S, 8.0f * S, 8.0f * S);

	// sprint / drag finish: small chequered flag
	if (RaceState->RaceDistance > 0.0f)
	{
		const FVector2D Finish = ToScreen(FVector2D(RaceState->FinishLocation.X, RaceState->FinishLocation.Y));
		const float Cell = 5.0f * S;
		for (int32 Index = 0; Index < 9; ++Index)
		{
			const int32 CX = Index % 3;
			const int32 CY = Index / 3;
			DrawRect((CX + CY) % 2 == 0 ? FLinearColor::Black : FLinearColor::White, Finish.X + (CX - 1.5f) * Cell, Finish.Y + (CY - 1.5f) * Cell, Cell, Cell);
		}
	}

	for (const FURRacerState& Racer : RaceState->Racers)
	{
		const APawn* Car = Racer.Vehicle;
		if (!Car)
		{
			continue;
		}
		const bool bMe = Car == Vehicle;
		const FVector Location = Car->GetActorLocation();
		const FVector2D P = ToScreen(FVector2D(Location.X, Location.Y));
		const float Dot = (bMe ? 13.0f : 9.0f) * S;
		DrawRect(bMe ? URHUDColors::Player : URHUDColors::Opponent, P.X - Dot * 0.5f, P.Y - Dot * 0.5f, Dot, Dot);
	}
}

void AURHUD::DrawWrongWay(const AUltimateRacingV2Pawn* Vehicle)
{
	const AURRaceTrack* Track = CachedTrack.Get();
	if (!Track || Vehicle->GetSpeedKmh() < 10.0f)
	{
		return;
	}

	const float Distance = Track->GetDistanceAtLocation(Vehicle->GetActorLocation());
	const FVector Moving = Vehicle->GetVelocity().GetSafeNormal2D();
	if (FVector::DotProduct(Moving, Track->GetDirectionAtDistance(Distance)) < -0.4f)
	{
		const float Blink = FMath::Frac(GetWorld()->GetTimeSeconds() * 1.5f) < 0.6f ? 1.0f : 0.35f;
		DrawTextAligned(TEXT("WRONG WAY"), URHUDColors::Bad * Blink, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.2f, LargeFont, 2.6f * UIScale, 0.5f, 0.5f);
	}
}

void AURHUD::DrawResults(const AURRaceGameState* RaceState)
{
	const FURRacerState* Me = RaceState->FindRacer(GetOwningPawn());
	const bool bRaceOver = RaceState->Phase == EURRacePhase::Finished;
	if (!bRaceOver && !(Me && Me->bFinished))
	{
		return;
	}

	const float S = UIScale;
	const TArray<const FURRacerState*> Standings = RaceState->GetStandings();
	const float RowH = 42.0f * S;
	const float W = 980.0f * S;
	const AUltimateRacingV2PlayerController* PC = Cast<AUltimateRacingV2PlayerController>(GetOwningPlayerController());
	const bool bShowReward = PC && PC->HasRaceReward();
	const UURChampionshipSubsystem* Championship = RaceState->ChampionshipRounds > 0 ? UURChampionshipSubsystem::Get(this) : nullptr;
	const bool bShowChampionship = Championship && Championship->IsActive() && bRaceOver && Championship->GetRoundsRecorded() > 0;
	const TArray<FURChampionshipEntry> Table = bShowChampionship ? Championship->GetStandings() : TArray<FURChampionshipEntry>();
	const bool bDrift = RaceState->Mode == EURRaceMode::Drift;
	const bool bSpeedTrap = RaceState->Mode == EURRaceMode::SpeedTrap;
	const bool bCheckpoint = RaceState->Mode == EURRaceMode::Checkpoint;
	const float CareerH = DrawCareerResult(RaceState, 0.0f, 0.0f, true);
	const float H = 150.0f * S + RowH * Standings.Num() + (bShowReward ? 70.0f * S : 0.0f) + CareerH + (bShowChampionship ? 60.0f * S + 30.0f * S * FMath::Min(Table.Num(), 6) : 0.0f);
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = (Canvas->ClipY - H) * 0.45f;

	DrawPanel(X, Y, W, H, 0.78f);
	DrawText(FString::Printf(TEXT("%s RESULTS  -  %s"), *GetModeLabel(RaceState), *RaceState->TrackName.ToUpper()), URHUDColors::Text, X + 30.0f * S, Y + 18.0f * S, MediumFont, 1.3f * S);

	const float ColPos = X + 30.0f * S;
	const float ColName = X + 110.0f * S;
	const float ColCar = X + 380.0f * S;
	const float ColTime = X + 640.0f * S;
	const float ColBest = X + 810.0f * S;
	const float HeaderY = Y + 70.0f * S;
	DrawText(TEXT("POS"), URHUDColors::Dim, ColPos, HeaderY, SmallFont, 1.1f * S);
	DrawText(TEXT("DRIVER"), URHUDColors::Dim, ColName, HeaderY, SmallFont, 1.1f * S);
	DrawText(TEXT("CAR"), URHUDColors::Dim, ColCar, HeaderY, SmallFont, 1.1f * S);
	DrawText(bDrift ? TEXT("SCORE") : (bSpeedTrap ? TEXT("CAMERAS") : TEXT("TIME")), URHUDColors::Dim, ColTime, HeaderY, SmallFont, 1.1f * S);
	const bool bDrag = RaceState->Mode == EURRaceMode::Drag;
	const bool bSprint = RaceState->Mode == EURRaceMode::Sprint;
	DrawText(bDrag ? TEXT("TRAP SPEED") : (bSprint ? TEXT("AVG SPEED") : (bCheckpoint ? TEXT("TIME LEFT") : TEXT("BEST LAP"))), URHUDColors::Dim, ColBest, HeaderY, SmallFont, 1.1f * S);

	const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();
	float RowY = HeaderY + 32.0f * S;
	for (const FURRacerState* Racer : Standings)
	{
		const bool bMe = Racer == Me;
		if (bMe)
		{
			DrawRect(FLinearColor(0.0f, 0.5f, 0.8f, 0.25f), X + 12.0f * S, RowY - 6.0f * S, W - 24.0f * S, RowH - 4.0f * S);
		}
		const FLinearColor Color = bMe ? URHUDColors::Player : URHUDColors::Text;
		const FURVehicleSpec* Spec = Catalog->FindSpec(Racer->VehicleId);

		DrawText(FString::FromInt(Racer->Position), Color, ColPos, RowY, MediumFont, 1.0f * S);
		DrawText(Racer->DisplayName, Color, ColName, RowY, MediumFont, 1.0f * S);
		DrawText(Spec ? Spec->DisplayName : Racer->VehicleId.ToString(), Color, ColCar, RowY, MediumFont, 0.9f * S);
		FString TimeText;
		if (bDrift)
		{
			TimeText = FString::FormatAsNumber(Racer->DriftScore);
		}
		else if (bSpeedTrap && !Racer->bDNF)
		{
			TimeText = FString::Printf(TEXT("%s km/h"), *FString::FormatAsNumber(FMath::RoundToInt(Racer->SpeedTrapTotal)));
		}
		else if (Racer->bFinished)
		{
			TimeText = FURRaceRules::FormatTime(Racer->FinishTime);
		}
		else
		{
			TimeText = Racer->bEliminated ? TEXT("OUT") : (Racer->bDNF ? (bCheckpoint ? TEXT("TIME UP") : TEXT("DNF")) : TEXT("RACING"));
		}
		DrawText(TimeText, Color, ColTime, RowY, MediumFont, 1.0f * S);
		FString BestText = FURRaceRules::FormatTime(Racer->BestLap);
		if (bCheckpoint)
		{
			BestText = Racer->bFinished ? FString::Printf(TEXT("%.1f s"), Racer->TimeLeft) : FString(TEXT("-"));
		}
		else if (bDrag)
		{
			BestText = Racer->TrapSpeedKmh > 0.0f ? FString::Printf(TEXT("%.1f km/h"), Racer->TrapSpeedKmh) : FString(TEXT("-"));
		}
		else if (bSprint)
		{
			BestText = Racer->bFinished && Racer->FinishTime > 0.0f ? FString::Printf(TEXT("%.0f km/h"), RaceState->RaceDistance / Racer->FinishTime * 0.036f) : FString(TEXT("-"));
		}
		DrawText(BestText, Color, ColBest, RowY, MediumFont, 1.0f * S);
		RowY += RowH;
	}

	if (bShowReward)
	{
		const FURRaceRewardSummary& Reward = PC->GetLastRaceReward();
		FString Detail = FString::Printf(TEXT("race %d"), Reward.RaceCoins);
		if (Reward.PositionBonus > 0) { Detail += FString::Printf(TEXT("  +  podium %d"), Reward.PositionBonus); }
		if (Reward.RecordBonus > 0)   { Detail += FString::Printf(TEXT("  +  lap record %d"), Reward.RecordBonus); }
		if (Reward.MilestoneBonus > 0) { Detail += FString::Printf(TEXT("  +  %s %d"), *Reward.MilestoneText, Reward.MilestoneBonus); }

		const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
		DrawText(FString::Printf(TEXT("REWARD  +%d COINS"), Reward.Total()), Gold, X + 30.0f * S, RowY + 6.0f * S, MediumFont, 1.2f * S);
		DrawText(Detail, URHUDColors::Dim, X + 30.0f * S, RowY + 40.0f * S, SmallFont, 1.1f * S);
		RowY += 70.0f * S;
	}

	if (CareerH > 0.0f)
	{
		DrawCareerResult(RaceState, X + 30.0f * S, RowY, false);
		RowY += CareerH;
	}

	if (bShowChampionship)
	{
		const FLinearColor Gold(1.0f, 0.78f, 0.15f, 1.0f);
		FString Heading = FString::Printf(TEXT("CHAMPIONSHIP STANDINGS  (after round %d of %d)"), Championship->GetRoundsRecorded(), Championship->GetNumRounds());
		if (Championship->IsComplete() && Championship->FinalPlayerPosition > 0)
		{
			Heading = FString::Printf(TEXT("CHAMPIONSHIP FINAL  -  YOU FINISHED P%d%s"), Championship->FinalPlayerPosition,
				Championship->FinalPlayerBonus > 0 ? *FString::Printf(TEXT("  -  BONUS +%d COINS"), Championship->FinalPlayerBonus) : TEXT(""));
		}
		DrawText(Heading, Gold, X + 30.0f * S, RowY + 8.0f * S, MediumFont, 1.0f * S);
		RowY += 46.0f * S;
		for (int32 Index = 0; Index < FMath::Min(Table.Num(), 6); ++Index)
		{
			const bool bMeRow = Me && Table[Index].Name == Me->DisplayName;
			DrawText(FString::Printf(TEXT("%d.  %s"), Index + 1, *Table[Index].Name), bMeRow ? URHUDColors::Player : URHUDColors::Text, X + 50.0f * S, RowY, SmallFont, 1.15f * S);
			DrawText(FString::Printf(TEXT("%d pts   %d win%s"), Table[Index].Points, Table[Index].Wins, Table[Index].Wins == 1 ? TEXT("") : TEXT("s")),
				bMeRow ? URHUDColors::Player : URHUDColors::Dim, X + 380.0f * S, RowY, SmallFont, 1.15f * S);
			RowY += 30.0f * S;
		}
	}

	FString Footer = bRaceOver ? (RaceState->CareerEventId.IsNone() ? TEXT("ENTER / (R3)  RACE AGAIN        ESC  MENU") : TEXT("ENTER / (R3)  RETRY EVENT        ESC  MENU"))
		: TEXT("WAITING FOR THE OTHER RACERS...");
	if (bRaceOver && bShowChampionship)
	{
		Footer = Championship->IsComplete() ? TEXT("ENTER / (R3)  FINISH CHAMPIONSHIP        ESC  MENU") : TEXT("ENTER / (R3)  NEXT ROUND        ESC  MENU");
	}
	DrawTextAligned(Footer, bRaceOver ? URHUDColors::Warn : URHUDColors::Dim, X + W * 0.5f, Y + H - 34.0f * S, MediumFont, 1.0f * S, 0.5f, 0.5f);
}

void AURHUD::DrawNotification()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (NotificationText.IsEmpty() || Now > NotificationEndTime)
	{
		return;
	}
	const float Alpha = FMath::Clamp((NotificationEndTime - Now) / 0.4f, 0.0f, 1.0f);
	FLinearColor Color = URHUDColors::Text;
	Color.A = Alpha;
	DrawTextAligned(NotificationText, Color, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.12f, MediumFont, 1.4f * UIScale, 0.5f, 0.5f);
}

void AURHUD::DrawHelp()
{
	static const TCHAR* Lines[][2] =
	{
		{ TEXT("W / S  or  RT / LT"), TEXT("Throttle / Brake & reverse") },
		{ TEXT("A / D  or  Left stick"), TEXT("Steer") },
		{ TEXT("Space   LB"), TEXT("Handbrake (drift)") },
		{ TEXT("Shift / E   RB"), TEXT("Nitro boost (drift and jump to refill)") },
		{ TEXT("In the air"), TEXT("W/S flip, A/D spin, + Space barrel roll") },
		{ TEXT("C / Tab   Y / View"), TEXT("Change camera") },
		{ TEXT("[ / ]   D-pad left / right"), TEXT("Camera field of view") },
		{ TEXT("G   D-pad down"), TEXT("Arcade / Simulation handling") },
		{ TEXT("B / T"), TEXT("ABS / Traction control on/off") },
		{ TEXT("Backspace"), TEXT("Reset car onto the track") },
		{ TEXT("Esc / P   Menu"), TEXT("Pause menu") },
		{ TEXT("L"), TEXT("Headlights") },
		{ TEXT("Enter   R3"), TEXT("Race again (results screen)") },
		{ TEXT("F1"), TEXT("Show / hide this help") },
	};

	const float S = UIScale;
	const float RowH = 34.0f * S;
	const float W = 760.0f * S;
	const float H = 80.0f * S + RowH * UE_ARRAY_COUNT(Lines);
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = (Canvas->ClipY - H) * 0.5f;

	DrawPanel(X, Y, W, H, 0.82f);
	DrawText(TEXT("CONTROLS"), URHUDColors::Text, X + 30.0f * S, Y + 18.0f * S, MediumFont, 1.3f * S);
	float RowY = Y + 66.0f * S;
	for (const auto& Line : Lines)
	{
		DrawText(Line[0], URHUDColors::Accent, X + 30.0f * S, RowY, SmallFont, 1.15f * S);
		DrawText(Line[1], URHUDColors::Text, X + 330.0f * S, RowY, SmallFont, 1.15f * S);
		RowY += RowH;
	}
}
