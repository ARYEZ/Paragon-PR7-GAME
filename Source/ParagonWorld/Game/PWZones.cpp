#include "Game/PWZones.h"
#include "Game/PWSaveGame.h"
#include "Actors/PWZoneBuilder.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

const FName UPWZoneSubsystem::CityId(TEXT("City"));
const FName UPWZoneSubsystem::CityStart(TEXT("CityStart"));
const FName UPWZoneSubsystem::CityStation(TEXT("CityStation"));

const TArray<FPWZoneDef>& UPWZoneSubsystem::All()
{
	static TArray<FPWZoneDef> Zones;
	if (Zones.Num() == 0)
	{
		// The city every hero starts in. Its map is the game's own; its two anchors are found when it loads.
		FPWZoneDef& City = Zones.AddDefaulted_GetRef();
		City.ZoneId = CityId;
		City.DisplayName = TEXT("the City");
		City.Map = TEXT("/Game/Maps/Lvl_City");
		City.SafeArrival = CityStart;
		City.Arrivals = { CityStart, CityStation };
		City.Connections.Add({ CityStation, EPWAnchorKind::Station, FName(TEXT("Junction")), FName(TEXT("Platform")) });

		// A small yard at the end of the line, built by code from plain shapes: the place travel is proved against
		// until the first real district arrives.
		FPWZoneDef& Junction = Zones.AddDefaulted_GetRef();
		Junction.ZoneId = FName(TEXT("Junction"));
		Junction.DisplayName = TEXT("Kestrel Junction");
		Junction.Map = TEXT("/Engine/Maps/Entry");
		Junction.Builder = APWZoneJunction::StaticClass();
		Junction.MinLevel = 1;
		Junction.MaxLevel = 10;
		Junction.FlightCeiling = 2500.f;
		Junction.Bounds = FBox(FVector(-6000.f, -6000.f, -400.f), FVector(6000.f, 6000.f, 3200.f));
		Junction.SafeArrival = FName(TEXT("Yard"));
		Junction.Arrivals = { FName(TEXT("Platform")), FName(TEXT("Yard")) };
		Junction.Connections.Add({ FName(TEXT("Platform")), EPWAnchorKind::Station, CityId, CityStation });

		// Never on the map: a zone whose pack is not installed, for checking that travel refuses it cleanly.
		FPWZoneDef& Absent = Zones.AddDefaulted_GetRef();
		Absent.ZoneId = FName(TEXT("ProbeAbsent"));
		Absent.DisplayName = TEXT("a place that is not installed");
		Absent.Map = TEXT("/Engine/Maps/Entry");
		Absent.RequiredPacks = { TEXT("/Game/PWNoSuchPack") };
		Absent.SafeArrival = FName(TEXT("Nowhere"));
		Absent.Arrivals = { FName(TEXT("Nowhere")) };
		Absent.bTestOnly = true;
	}
	return Zones;
}

const FPWZoneDef* UPWZoneSubsystem::Find(FName ZoneId)
{
	for (const FPWZoneDef& Def : All())
	{
		if (Def.ZoneId == ZoneId)
		{
			return &Def;
		}
	}
	return nullptr;
}

UPWZoneSubsystem* UPWZoneSubsystem::Get(const UObject* WorldContext)
{
	const UGameInstance* Game = WorldContext ? UGameplayStatics::GetGameInstance(WorldContext) : nullptr;
	return Game ? Game->GetSubsystem<UPWZoneSubsystem>() : nullptr;
}

bool UPWZoneSubsystem::HasPack(const FString& Root)
{
	FString Folder;
	return FPackageName::TryConvertLongPackageNameToFilename(Root / TEXT(""), Folder) && IFileManager::Get().DirectoryExists(*Folder);
}

bool UPWZoneSubsystem::Preflight(FName ZoneId, FName AnchorId, FString& OutWhy) const
{
	const FPWZoneDef* Def = Find(ZoneId);
	if (!Def)
	{
		OutWhy = TEXT("That line does not go anywhere yet.");
		return false;
	}
	for (const FString& Pack : Def->RequiredPacks)
	{
		if (!HasPack(Pack))
		{
			OutWhy = FString::Printf(TEXT("%s is not installed on this PC."), *Def->DisplayName);
			return false;
		}
	}
	if (!AnchorId.IsNone() && !Def->Arrivals.Contains(AnchorId))
	{
		OutWhy = FString::Printf(TEXT("There is no such stop in %s."), *Def->DisplayName);
		return false;
	}
	return true;
}

void UPWZoneSubsystem::BeginTrip(FName ZoneId, FName AnchorId, UPWSaveGame* Hero)
{
	PendingZone = ZoneId;
	PendingAnchor = AnchorId;
	bTravelling = true;
	Carried = Hero;
	ShowTravelScreen(ZoneId, true);
}

FString UPWZoneSubsystem::GetTripMap() const
{
	const FPWZoneDef* Def = Find(PendingZone);
	return Def ? Def->Map : FString();
}

FString UPWZoneSubsystem::GetTripOptions() const
{
	// (The game mode is named for the code-built zones, whose empty map has none of its own.)
	return FString::Printf(TEXT("zone=%s?arrive=%s?game=/Script/ParagonWorld.PWGameMode"), *PendingZone.ToString(), *PendingAnchor.ToString());
}

void UPWZoneSubsystem::ConfirmArrival(FName ZoneId, FName AnchorId)
{
	Zone = ZoneId;
	Anchor = AnchorId;
	ClearTrip();
}

void UPWZoneSubsystem::ClearTrip()
{
	HideTravelScreen();
	PendingZone = NAME_None;
	PendingAnchor = NAME_None;
	bTravelling = false;
	bRecovering = false;
}

void UPWZoneSubsystem::ReadFrom(const UPWSaveGame* Save)
{
	if (!Save)
	{
		return;
	}
	bReadSave = true;
	// A hero saved before there were zones has no zone: that is the city.
	Zone = Save->ZoneId.IsNone() ? CityId : Save->ZoneId;
	Anchor = Save->ArrivalAnchor;
	LastStation = Save->LastStation;
	DoorZone = Save->DoorZone;
	DoorAnchor = Save->DoorAnchor;
	DoorMission = Save->DoorMission;
	DoorSpot = Save->DoorSpot;
}

void UPWZoneSubsystem::WriteTo(UPWSaveGame* Save) const
{
	if (!Save)
	{
		return;
	}
	Save->ZoneId = Zone.IsNone() ? CityId : Zone;
	Save->ArrivalAnchor = Anchor;
	Save->LastStation = LastStation;
	Save->DoorZone = DoorZone;
	Save->DoorAnchor = DoorAnchor;
	Save->DoorMission = DoorMission;
	Save->DoorSpot = DoorSpot;
}

const UPWSaveGame* UPWZoneSubsystem::TakeCarriedHero()
{
	const UPWSaveGame* Hero = Carried;
	Carried = nullptr;
	return Hero;
}

void UPWZoneSubsystem::ForgetSession()
{
	Carried = nullptr;
	ClearTrip();
	Zone = Anchor = LastStation = NAME_None;
	ForgetDoor();
	bResumed = false;
	bReadSave = false;
}

void UPWZoneSubsystem::RememberDoor(FName Mission, const FVector& Spot, FName InAnchor)
{
	DoorZone = Zone.IsNone() ? CityId : Zone;
	DoorAnchor = InAnchor;
	DoorMission = Mission;
	DoorSpot = Spot;
}

void UPWZoneSubsystem::ForgetDoor()
{
	DoorZone = DoorAnchor = DoorMission = NAME_None;
	DoorSpot = FVector::ZeroVector;
}
