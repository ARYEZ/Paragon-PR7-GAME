#include "Game/PWZones.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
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
		Junction.bSafe = true;
		Junction.Arrivals = { FName(TEXT("Platform")), FName(TEXT("Yard")) };
		Junction.Connections.Add({ FName(TEXT("Platform")), EPWAnchorKind::Station, CityId, CityStation });
		Junction.Connections.Add({ FName(TEXT("PlatformNorth")), EPWAnchorKind::Station, FName(TEXT("Rimewatch")), FName(TEXT("Arrive")) });
		Junction.Connections.Add({ FName(TEXT("PlatformSouth")), EPWAnchorKind::Station, FName(TEXT("Halcyon")), FName(TEXT("Arrive")) });
		Junction.Arrivals.Add(FName(TEXT("PlatformNorth")));
		Junction.Arrivals.Add(FName(TEXT("PlatformSouth")));
		static const TCHAR* const MoreLines[][2] = { { TEXT("PlatformSand"), TEXT("Amarketh") }, { TEXT("PlatformTemple"), TEXT("Ushemra") },
			{ TEXT("PlatformNeon"), TEXT("LumenRow") }, { TEXT("PlatformSpire"), TEXT("Aurelis") }, { TEXT("PlatformCanyon"), TEXT("Canyon") }, { TEXT("PlatformStar"), TEXT("Xenolith") } };
		for (const TCHAR* const* Line : MoreLines)
		{
			Junction.Connections.Add({ FName(Line[0]), EPWAnchorKind::Station, FName(Line[1]), FName(TEXT("Arrive")) });
			Junction.Arrivals.Add(FName(Line[0]));
		}

		// Places that are a pack's own level, opened as it is: the game finds the ground, the gang corners and a place
		// for a contact by itself. Each needs its pack, and is left off the line without it.
		FPWZoneDef& Rime = Zones.AddDefaulted_GetRef();
		Rime.ZoneId = FName(TEXT("Rimewatch"));
		Rime.DisplayName = TEXT("Frostfall");
		Rime.Map = TEXT("/Game/InfinityBladeIceLands/Maps/FrozenCove");
		Rime.Builder = APWZoneMapBuilder::StaticClass();
		Rime.RequiredPacks = { TEXT("/Game/InfinityBladeIceLands") };
		Rime.MinLevel = 5;
		Rime.MaxLevel = 20;
		Rime.SafeArrival = FName(TEXT("Arrive"));
		Rime.Arrivals = { FName(TEXT("Arrive")) };
		Rime.Connections.Add({ FName(TEXT("Arrive")), EPWAnchorKind::Station, FName(TEXT("Junction")), FName(TEXT("PlatformNorth")) });
		Rime.AutoGangs = 4;
		Rime.GangLabels = { TEXT("THE FROZEN STAIR"), TEXT("THE WHALEBONE CAMP"), TEXT("THE BLUE HOLLOW"), TEXT("THE SHELF") };
		Rime.GangTags = { FName(TEXT("Hollow")), FName(TEXT("Scrap")), FName(TEXT("Hollow")), FName(TEXT("Gilt")) };
		Rime.ContactName = TEXT("Warden Sigrun Hale");

		// Four more of the same kind, each on its own platform at the junction.
		struct FPackZone
		{
			const TCHAR* Id; const TCHAR* Name; const TCHAR* Map; const TCHAR* Pack; const TCHAR* Platform; int32 MinLevel; int32 MaxLevel;
			const TCHAR* Labels[4]; const TCHAR* Tags[4]; const TCHAR* Contact;
		};
		static const FPackZone PackZones[] = {
			{ TEXT("Amarketh"), TEXT("Kemet"), TEXT("/Game/Ancient_City/Level/L_ancient_city"), TEXT("/Game/Ancient_City"), TEXT("PlatformSand"), 10, 30,
				{ TEXT("THE DYERS' STEPS"), TEXT("THE GRAIN COURT"), TEXT("THE WELL OF KITES"), TEXT("THE POTTERS' ROW") }, { TEXT("Scrap"), TEXT("Gilt"), TEXT("Hollow"), TEXT("Scrap") }, TEXT("Scribe Neferu Kal") },
			{ TEXT("Ushemra"), TEXT("The Temples of Kemet"), TEXT("/Game/Egyptian_Temple_kit/Levels/L_Egyptian_temple"), TEXT("/Game/Egyptian_Temple_kit"), TEXT("PlatformTemple"), 12, 32,
				{ TEXT("THE HALL OF PILLARS"), TEXT("THE JACKAL GATE"), TEXT("THE LAMP COURT"), TEXT("THE SEALED STAIR") }, { TEXT("Gilt"), TEXT("Hollow"), TEXT("Gilt"), TEXT("Hollow") }, TEXT("Keeper Amunet Sor") },
			// (The Ghost Legion's district: every corner here is held by the company.)
			{ TEXT("LumenRow"), TEXT("Neo Meridian"), TEXT("/Game/Cyberpunk_City/Level/L_Cyberpunk_city"), TEXT("/Game/Cyberpunk_City"), TEXT("PlatformNeon"), 15, 35,
				{ TEXT("THE NOODLE ARCADE"), TEXT("THE SIGNAL MARKET"), TEXT("THE UNDERPASS"), TEXT("THE PAWN STACKS") }, { TEXT("GhostLegion"), TEXT("GhostLegion"), TEXT("GhostLegion"), TEXT("GhostLegion") }, TEXT("Fixer Juno Okabe") },
			{ TEXT("Aurelis"), TEXT("New Atlantis"), TEXT("/Game/Sci_Fi_city/Maps/L_showcase_map"), TEXT("/Game/Sci_Fi_city"), TEXT("PlatformSpire"), 20, 40,
				{ TEXT("THE TRANSIT RING"), TEXT("THE CARGO TERRACE"), TEXT("THE GARDEN DECK"), TEXT("THE UNDERDECK") }, { TEXT("Gilt"), TEXT("Scrap"), TEXT("Hollow"), TEXT("Gilt") }, TEXT("Warden Sabine Okoro") },
			// The First Nation's own country: red rock and sand, and every camp in it is theirs.
			{ TEXT("Canyon"), TEXT("Mercy's Reach"), TEXT("/Game/Canyon_Desert_biome/Level/L_desert_biome"), TEXT("/Game/Canyon_Desert_biome"), TEXT("PlatformCanyon"), 18, 38,
				{ TEXT("THE WATCH LEDGE"), TEXT("THE RED FORD"), TEXT("THE STONE ARCH"), TEXT("THE HIGH CAMP") }, { TEXT("FirstNation"), TEXT("FirstNation"), TEXT("FirstNation"), TEXT("FirstNation") }, TEXT("Ranger Odessa Pike") },
			// A world that is not ours (Codex's Zone 05: Namar, on the living ridge, where an Earth drilling crew has gone missing).
			{ TEXT("Xenolith"), TEXT("Xenolith"), TEXT("/Game/Monolith_megastructure/Level/L_showcase_level"), TEXT("/Game/Monolith_megastructure"), TEXT("PlatformStar"), 13, 17,
				{ TEXT("THE WHITE RAIL"), TEXT("THE RELIEF DESK"), TEXT("THE PAYROLL AWNING"), TEXT("THE BLUE CURB") }, { TEXT("Hollow"), TEXT("Hollow"), TEXT("Hollow"), TEXT("Hollow") }, TEXT("Dr. Juno Pell") },
		};
		for (const FPackZone& P : PackZones)
		{
			FPWZoneDef& Z = Zones.AddDefaulted_GetRef();
			Z.ZoneId = FName(P.Id);
			Z.DisplayName = P.Name;
			Z.Map = P.Map;
			Z.Builder = APWZoneMapBuilder::StaticClass();
			Z.RequiredPacks = { P.Pack };
			Z.MinLevel = P.MinLevel;
			Z.MaxLevel = P.MaxLevel;
			Z.SafeArrival = FName(TEXT("Arrive"));
			Z.Arrivals = { FName(TEXT("Arrive")) };
			Z.Connections.Add({ FName(TEXT("Arrive")), EPWAnchorKind::Station, FName(TEXT("Junction")), FName(P.Platform) });
			Z.AutoGangs = 4;
			for (int32 i = 0; i < 4; ++i)
			{
				Z.GangLabels.Add(P.Labels[i]);
				Z.GangTags.Add(FName(P.Tags[i]));
			}
			Z.ContactName = P.Contact;
			// A city of night: the gate's daylight strength would wash the street out.
			// (A city of night: black sky with the signs' colours in it, not a wash of blue and purple over everything.)
			// (A canyon's walking ground is its floor and ledges: camps closer together than in a city.)
			if (Z.ZoneId == FName(TEXT("Canyon")))
			{
				// Country of our own is laid out on the level's floor south and west of the rock, about a kilometre across and
				// walled by cliffs: small enough to fill properly. The zone ends at that wall.
				Z.Builder = APWZoneCanyon::StaticClass();
				Z.Bounds = FBox(FVector(-73000.f, -101000.f, -3000.f), FVector(63000.f, 45000.f, 45000.f));
				Z.FlightCeiling = 40000.f;
				// Twice the usual reach, and two more camps for the room.
				Z.Reach = 30000.f;
				Z.GangApart = 3000.f;
				Z.AutoGangs = 6;
				Z.bCampsAnywhere = true;
				Z.GangLabels.Append({ TEXT("THE DRY FALLS"), TEXT("THE EAGLE STAIR") });
				Z.GangTags.Append({ FName(TEXT("FirstNation")), FName(TEXT("FirstNation")) });
				// The comic look was drawn for streets and walls. On bumpy sand and rock its crease lines turn to scribble and its
				// shade to black: here only silhouettes are inked, the light is averaged wider, and shade stays lighter.
				Z.InkTweaks = TEXT("NormalEdge=3,Smooth=6,ShadeStops=1.6,DepthEdge=0.05,Bands=0.6");
			}
			if (Z.ZoneId == FName(TEXT("Xenolith")))
			{
				// Country of our own is laid out on the level's dunes round the megastructure. The zone ends where the dunes do.
				Z.Builder = APWZoneXenolith::StaticClass();
				Z.Bounds = FBox(FVector(-25000.f, -40500.f, -4000.f), FVector(50500.f, 25000.f, 42000.f));
				Z.FlightCeiling = 38000.f;
				Z.Reach = 9000.f;
			}
			if (Z.ZoneId == FName(TEXT("LumenRow"))) { Z.GateGlow = 0.3f; Z.SkyDim = 0.5f; Z.HazeDim = 0.5f; Z.Colour = 0.7f; Z.Exposure = -1.2f; }
		}

		FPWZoneDef& Halcyon = Zones.AddDefaulted_GetRef();
		Halcyon.ZoneId = FName(TEXT("Halcyon"));
		Halcyon.DisplayName = TEXT("Aeternum");
		Halcyon.Map = TEXT("/Game/UtopianCity/Maps/UtopianCityDemoMap");
		Halcyon.Builder = APWZoneMapBuilder::StaticClass();
		Halcyon.RequiredPacks = { TEXT("/Game/UtopianCity") };
		Halcyon.MinLevel = 8;
		Halcyon.MaxLevel = 25;
		Halcyon.SafeArrival = FName(TEXT("Arrive"));
		Halcyon.Arrivals = { FName(TEXT("Arrive")) };
		Halcyon.Connections.Add({ FName(TEXT("Arrive")), EPWAnchorKind::Station, FName(TEXT("Junction")), FName(TEXT("PlatformSouth")) });
		Halcyon.AutoGangs = 4;
		Halcyon.GangLabels = { TEXT("THE GLASS PROMENADE"), TEXT("THE LOWER CONCOURSE"), TEXT("THE SKYBRIDGE"), TEXT("THE FOUNTAIN COURT") };
		Halcyon.GangTags = { FName(TEXT("Gilt")), FName(TEXT("Scrap")), FName(TEXT("Gilt")), FName(TEXT("Hollow")) };
		Halcyon.ContactName = TEXT("Concierge Ilyas Thorne");
		Halcyon.bHasStart = true;
		Halcyon.Start = FVector(2258.f, 4568.f, 2510.f);
		Halcyon.Reach = 12000.f;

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
	LeadZone = NAME_None;
	bLeadBreach = false;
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

const TCHAR* UPWZoneSubsystem::ArtFileFor(FName ZoneId)
{
	// (The zones keep the ids their saves know them by; the names on the pictures are the names shown.)
	static const TCHAR* const Files[][2] = {
		{ TEXT("City"), TEXT("T_Zone_City.png") }, { TEXT("Junction"), TEXT("T_Zone_KestrelJunction.png") },
		{ TEXT("LumenRow"), TEXT("01-Neo-Meridian.png") }, { TEXT("Halcyon"), TEXT("02-Aeternum.png") },
		{ TEXT("Amarketh"), TEXT("03-Kemet.png") }, { TEXT("Ushemra"), TEXT("03-Kemet.png") },
		{ TEXT("Rimewatch"), TEXT("08-Frostfall.png") }, { TEXT("Aurelis"), TEXT("09-New-Atlantis.png") },
		// (No picture of the canyon has been made yet: the plain card with its name stands in until this file exists.)
		{ TEXT("Canyon"), TEXT("11-Thornwind-Canyon.png") }, { TEXT("Xenolith"), TEXT("05-Xenolith.png") } };
	for (const TCHAR* const* File : Files)
	{
		if (ZoneId == FName(File[0])) { return File[1]; }
	}
	return ZoneId == CityId ? Files[0][1] : nullptr;
}

UTexture2D* UPWZoneSubsystem::GetZoneArt(FName ZoneId)
{
	if (const TObjectPtr<UTexture2D>* Held = ZoneArt.Find(ZoneId))
	{
		return Held->Get();
	}
	UTexture2D* Art = nullptr;
	if (const TCHAR* File = ArtFileFor(ZoneId))
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("PW/UI/LoadingScreens/PNG") / File;
		if (FPaths::FileExists(Path)) { Art = FImageUtils::ImportFileAsTexture2D(Path); }
	}
	// (Remembered when missing too: the file is not looked for on every frame of the card.)
	ZoneArt.Add(ZoneId, Art);
	return Art;
}
