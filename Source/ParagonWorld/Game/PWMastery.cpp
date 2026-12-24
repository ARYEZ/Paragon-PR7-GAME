#include "Game/PWMastery.h"
#include "ParagonWorld.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const FPWMasteryFile* FPWMasteryZone::FindFile(FName Id) const
{
	return Files.FindByPredicate([Id](const FPWMasteryFile& F) { return F.Id == Id; });
}

const FPWMasteryPlace* FPWMasteryZone::FindDistrict(FName Id) const
{
	return Places.FindByPredicate([Id](const FPWMasteryPlace& P) { return P.District == Id; });
}

const FPWMasteryPlace* FPWMasteryZone::FindPlaque(FName Id) const
{
	return Places.FindByPredicate([Id](const FPWMasteryPlace& P) { return P.Plaque == Id; });
}

const FPWMasteryPlace* FPWMasteryZone::FindByAnchor(const FString& Label) const
{
	return Places.FindByPredicate([&Label](const FPWMasteryPlace& P) { return !P.Anchor.IsEmpty() && P.Anchor == Label; });
}

void UPWMasterySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Text;
	const FString Path = FPaths::ProjectConfigDir() / TEXT("ZoneMastery.json");
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		// No data file: no zone has mastery, and nothing is locked.
		Errors.Add(FString::Printf(TEXT("no data file at %s"), *Path));
	}
	else
	{
		Parse(Text, Zones, Errors);
	}
	for (const FString& Error : Errors) { UE_LOG(LogParagonWorld, Warning, TEXT("Zone Mastery: %s"), *Error); }
	for (const FPWMasteryZone& Zone : Zones)
	{
		UE_LOG(LogParagonWorld, Display, TEXT("Zone Mastery: %s edition %d, %d files, %d places, %d chapters, %d stories; gate %s"), *Zone.Zone.ToString(), Zone.Edition,
			Zone.Files.Num(), Zone.Places.Num(), Zone.History.Num(), Zone.Arcs.Num(), Zone.IsGateLive() ? TEXT("on") : TEXT("off"));
		for (const FString& Why : Zone.Unbound) { UE_LOG(LogParagonWorld, Display, TEXT("Zone Mastery: %s gate held off: %s"), *Zone.Zone.ToString(), *Why); }
	}
}

UPWMasterySubsystem* UPWMasterySubsystem::Get(const UObject* WorldContext)
{
	const UGameInstance* Instance = UGameplayStatics::GetGameInstance(WorldContext);
	return Instance ? Instance->GetSubsystem<UPWMasterySubsystem>() : nullptr;
}

const FPWMasteryZone* UPWMasterySubsystem::Find(FName Zone) const
{
	return Zones.FindByPredicate([Zone](const FPWMasteryZone& Z) { return Z.Zone == Zone; });
}

void UPWMasterySubsystem::BindDistricts(FName Zone, const TArray<FString>& Labels)
{
	FPWMasteryZone* Found = Zones.FindByPredicate([Zone](const FPWMasteryZone& Z) { return Z.Zone == Zone; });
	if (!Found)
	{
		return;
	}
	Found->Unbound.RemoveAll([](const FString& Why) { return Why.StartsWith(TEXT("district ")); });
	for (FPWMasteryPlace& Place : Found->Places)
	{
		if (!Labels.Contains(Place.Anchor))
		{
			Found->Unbound.Add(FString::Printf(TEXT("district %s (%s) is not built in the zone"), *Place.District.ToString(), *Place.Name));
			// (Nothing to stand in: no visit, no plaque.)
			Place.Anchor.Reset();
		}
	}
}

FPWMasteryZone UPWMasterySubsystem::MakeFixture(const FPWMasteryZone& From)
{
	FPWMasteryZone Copy = From;
	Copy.bWantGate = true;
	Copy.Unbound.Reset();
	return Copy;
}

bool UPWMasterySubsystem::Parse(const FString& Json, TArray<FPWMasteryZone>& OutZones, TArray<FString>& OutErrors)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutErrors.Add(TEXT("the data file is not valid JSON"));
		return false;
	}
	if (Root->GetIntegerField(TEXT("schema")) != 1)
	{
		OutErrors.Add(TEXT("the data file is of a schema this game does not read"));
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!Root->TryGetArrayField(TEXT("zones"), List))
	{
		OutErrors.Add(TEXT("the data file has no zones"));
		return false;
	}
	// A row is a list of strings, in the column order the file names.
	auto Rows = [](const TSharedPtr<FJsonObject>& From, const TCHAR* Field, int32 Columns, TArray<TArray<FString>>& Out) -> bool
	{
		const TArray<TSharedPtr<FJsonValue>>* Table = nullptr;
		if (!From->TryGetArrayField(Field, Table)) { return false; }
		for (const TSharedPtr<FJsonValue>& Row : *Table)
		{
			TArray<FString> Cells;
			for (const TSharedPtr<FJsonValue>& Cell : Row->AsArray()) { Cells.Add(Cell->AsString().TrimStartAndEnd()); }
			if (Cells.Num() != Columns || Cells.Contains(FString())) { return false; }
			Out.Add(MoveTemp(Cells));
		}
		return Out.Num() > 0;
	};
	for (const TSharedPtr<FJsonValue>& Entry : *List)
	{
		const TSharedPtr<FJsonObject> From = Entry->AsObject();
		if (!From.IsValid()) { continue; }
		FPWMasteryZone Zone;
		Zone.Zone = FName(*From->GetStringField(TEXT("zone")));
		const FString Tag = Zone.Zone.ToString();
		Zone.Edition = From->GetIntegerField(TEXT("edition"));
		Zone.Recovery = From->GetStringField(TEXT("recovery"));
		Zone.Signature = FName(*From->GetStringField(TEXT("signature")));
		Zone.SignatureName = From->GetStringField(TEXT("signatureName"));
		Zone.MasterTitle = From->GetStringField(TEXT("masterTitle"));
		From->TryGetBoolField(TEXT("enabled"), Zone.bWantGate);
		TArray<FString> Problems;
		const TArray<TSharedPtr<FJsonValue>>* Arcs = nullptr;
		if (From->TryGetArrayField(TEXT("requiredArcs"), Arcs))
		{
			for (const TSharedPtr<FJsonValue>& Arc : *Arcs) { Zone.Arcs.Add(FName(*Arc->AsString())); }
		}
		const TArray<TSharedPtr<FJsonValue>>* Desks = nullptr;
		if (From->TryGetArrayField(TEXT("desks"), Desks))
		{
			for (const TSharedPtr<FJsonValue>& Desk : *Desks) { Zone.Desks.Add(FName(*Desk->AsString())); }
		}
		TArray<TArray<FString>> Files, Places, History;
		if (!Rows(From, TEXT("files"), 5, Files)) { Problems.Add(TEXT("a file row is missing, short or has a blank")); }
		if (!Rows(From, TEXT("places"), 6, Places)) { Problems.Add(TEXT("a place row is missing, short or has a blank")); }
		if (!Rows(From, TEXT("history"), 5, History)) { Problems.Add(TEXT("a history row is missing, short or has a blank")); }
		const TSharedPtr<FJsonObject>* Anchors = nullptr;
		From->TryGetObjectField(TEXT("districtAnchors"), Anchors);
		for (const TArray<FString>& Row : Files) { Zone.Files.Add({ FName(*Row[0]), Row[1], FName(*Row[2]), Row[3], Row[4] }); }
		for (const TArray<FString>& Row : Places)
		{
			FPWMasteryPlace Place{ FName(*Row[0]), Row[1], FName(*Row[2]), Row[3], Row[4], Row[5], FString() };
			if (Anchors) { (*Anchors)->TryGetStringField(Row[0], Place.Anchor); }
			Zone.Places.Add(MoveTemp(Place));
		}
		for (const TArray<FString>& Row : History) { Zone.History.Add({ FName(*Row[0]), Row[1], FName(*Row[2]), Row[3], Row[4] }); }
		const TSharedPtr<FJsonObject>* Sources = nullptr;
		if (From->TryGetObjectField(TEXT("arcSources"), Sources))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Source : (*Sources)->Values) { Zone.ArcSources.Add(FName(*Source.Key), Source.Value->AsString()); }
		}

		// What makes a manifest unusable: it is left out, and its zone is as it was before there was mastery.
		if (Zone.Zone.IsNone() || Zone.Signature.IsNone() || Zone.MasterTitle.IsEmpty() || Zone.Recovery.IsEmpty()) { Problems.Add(TEXT("no zone, signature, title or recovery desk")); }
		if (Zone.Arcs.Num() == 0 || Zone.Arcs.Contains(Zone.Signature)) { Problems.Add(TEXT("no regional stories, or the signature is one of them")); }
		TSet<FName> Seen;
		auto Once = [&Seen, &Problems](const TCHAR* Kind, FName Id)
		{
			const FName Full(*FString::Printf(TEXT("%s.%s"), Kind, *Id.ToString()));
			if (Seen.Contains(Full)) { Problems.Add(FString::Printf(TEXT("%s %s is listed twice"), Kind, *Id.ToString())); }
			Seen.Add(Full);
		};
		for (const FName Arc : Zone.Arcs) { Once(TEXT("story"), Arc); }
		for (const FPWMasteryFile& File : Zone.Files)
		{
			Once(TEXT("file"), File.Id);
			if (!Zone.Arcs.Contains(File.DeskAfterArc)) { Problems.Add(FString::Printf(TEXT("file %s has no way to be recovered"), *File.Id.ToString())); }
		}
		for (const FPWMasteryPlace& Place : Zone.Places) { Once(TEXT("district"), Place.District); Once(TEXT("plaque"), Place.Plaque); }
		TSet<FName> Granting;
		for (const FPWMasteryHistory& Chapter : Zone.History)
		{
			Once(TEXT("chapter"), Chapter.Chapter);
			Granting.Add(Chapter.Arc);
			if (!Zone.Arcs.Contains(Chapter.Arc)) { Problems.Add(FString::Printf(TEXT("chapter %s is granted by a story that is not required"), *Chapter.Chapter.ToString())); }
		}
		if (Problems.Num() > 0)
		{
			for (const FString& Problem : Problems) { OutErrors.Add(FString::Printf(TEXT("%s left out: %s"), *Tag, *Problem)); }
			continue;
		}
		// What only holds the gate off: the zone still keeps its log.
		for (const FName Arc : Zone.Arcs)
		{
			if (!Zone.ArcSources.Contains(Arc)) { Zone.Unbound.Add(FString::Printf(TEXT("story %s cannot be played in this build"), *Arc.ToString())); }
		}
		for (const FPWMasteryPlace& Place : Zone.Places)
		{
			if (Place.Anchor.IsEmpty()) { Zone.Unbound.Add(FString::Printf(TEXT("district %s (%s) has no place in the zone"), *Place.District.ToString(), *Place.Name)); }
		}
		OutZones.Add(MoveTemp(Zone));
	}
	return OutZones.Num() > 0;
}

FName UPWMasterySubsystem::Key(FName Zone, const TCHAR* Kind, FName Id)
{
	return Id.IsNone() ? FName(*FString::Printf(TEXT("ZM.%s.%s"), *Zone.ToString(), Kind)) : FName(*FString::Printf(TEXT("ZM.%s.%s.%s"), *Zone.ToString(), Kind, *Id.ToString()));
}

const TCHAR* UPWMasterySubsystem::SealName(int32 Seal)
{
	static const TCHAR* const Names[] = { TEXT("Intelligence"), TEXT("Explorer"), TEXT("Historian"), TEXT("Protector") };
	return Seal >= 0 && Seal < EPWSeal::Num ? Names[Seal] : TEXT("");
}

FPWMasteryView UPWMasterySubsystem::View(const FPWMasteryZone& Zone, const FPWMasteryState& State)
{
	FPWMasteryView Out;
	const FName Z = Zone.Zone;
	auto Has = [&State, Z](const TCHAR* Kind, FName Id = NAME_None) { return State.Receipts.Contains(Key(Z, Kind, Id)); };
	Out.Need[EPWSeal::Intelligence] = Zone.Files.Num();
	Out.Need[EPWSeal::Explorer] = Zone.Places.Num() * 2;
	Out.Need[EPWSeal::Historian] = Zone.History.Num();
	Out.Need[EPWSeal::Protector] = Zone.Arcs.Num();
	// The first thing still missing in each row is what to do next; asked for in the order a new hero meets them.
	FString Missing[EPWSeal::Num];
	for (const FPWMasteryPlace& Place : Zone.Places)
	{
		if (Has(TEXT("Visit"), Place.District)) { ++Out.Have[EPWSeal::Explorer]; }
		else if (Missing[EPWSeal::Explorer].IsEmpty()) { Missing[EPWSeal::Explorer] = FString::Printf(TEXT("Visit %s."), *Place.Name); }
	}
	for (const FPWMasteryPlace& Place : Zone.Places)
	{
		if (Has(TEXT("Read"), Place.Plaque)) { ++Out.Have[EPWSeal::Explorer]; }
		else if (Missing[EPWSeal::Explorer].IsEmpty()) { Missing[EPWSeal::Explorer] = FString::Printf(TEXT("Read the plaque at the %s, %s."), *Place.Site.ToLower(), *Place.Name); }
	}
	// A lead is given only for somebody whose story the hero has reached (every story before theirs finished):
	// a lead to a later story's people would tell that story before it is played.
	auto Reached = [&Zone, &Has](FName Arc)
	{
		for (const FName Each : Zone.Arcs)
		{
			if (Each == Arc) { return true; }
			if (!Has(TEXT("Arc"), Each)) { return false; }
		}
		return true;
	};
	for (const FPWMasteryFile& File : Zone.Files)
	{
		if (Has(TEXT("File"), File.Id)) { ++Out.Have[EPWSeal::Intelligence]; }
		// (The lead, never the name: who it is may be the story's to tell.)
		else if (Missing[EPWSeal::Intelligence].IsEmpty() && Reached(File.DeskAfterArc)) { Missing[EPWSeal::Intelligence] = File.Hint + TEXT("."); }
	}
	if (Missing[EPWSeal::Intelligence].IsEmpty()) { Missing[EPWSeal::Intelligence] = TEXT("The rest of this zone's people are met in its later stories."); }
	for (const FName Arc : Zone.Arcs)
	{
		if (Has(TEXT("Arc"), Arc)) { ++Out.Have[EPWSeal::Protector]; }
		else if (Missing[EPWSeal::Protector].IsEmpty()) { Missing[EPWSeal::Protector] = FString::Printf(TEXT("Finish the story %s."), *Arc.ToString()); }
	}
	for (const FPWMasteryHistory& Chapter : Zone.History)
	{
		if (Has(TEXT("History"), Chapter.Chapter)) { ++Out.Have[EPWSeal::Historian]; }
		else if (Missing[EPWSeal::Historian].IsEmpty()) { Missing[EPWSeal::Historian] = FString::Printf(TEXT("The story %s restores a chapter of the timeline."), *Chapter.Arc.ToString()); }
	}
	// A seal once earned is kept, also when a later edition asks for more.
	int64 Top = 0, Bottom = 1;
	for (int32 i = 0; i < EPWSeal::Num; ++i)
	{
		Out.bSeal[i] = Has(TEXT("Seal"), FName(SealName(i))) || (Out.Need[i] > 0 && Out.Have[i] >= Out.Need[i]);
		const int32 Need = FMath::Max(Out.Need[i], 1);
		const int32 Have = Out.bSeal[i] ? Need : FMath::Min(Out.Have[i], Need);
		Top = Top * Need + int64(Have) * Bottom;
		Bottom *= Need;
	}
	Out.bAvailable = Has(TEXT("Available"));
	Out.bMaster = Has(TEXT("Master"));
	Out.bInProgress = !Out.bMaster && (Has(TEXT("Continue")) || Has(TEXT("Started")));
	// A quarter for each row; never a hundred before the door is really open.
	Out.Percent = Out.bAvailable ? 100 : FMath::Min(99, int32((25 * Top) / Bottom));
	for (int32 i = 0; i < EPWSeal::Num && Out.Next.IsEmpty(); ++i)
	{
		if (!Out.bSeal[i]) { Out.Next = Missing[i]; }
	}
	return Out;
}

bool UPWMasterySubsystem::Reduce(const FPWMasteryZone& Zone, FPWMasteryState& State, EPWMasteryEvent Event, FName Id, TArray<FString>& Says)
{
	const FName Z = Zone.Zone;
	FPWMasteryState Work = State;
	auto Add = [&Work, Z](const TCHAR* Kind, FName Item = NAME_None) -> bool
	{
		bool bAlready = false;
		Work.Receipts.Add(Key(Z, Kind, Item), &bAlready);
		return !bAlready;
	};
	// Only what the zone's manifest asks for is taken; anything else is ignored, as is a second time.
	bool bNew = false;
	FString Receipt;
	switch (Event)
	{
	case EPWMasteryEvent::FileViewed:
		if (const FPWMasteryFile* File = Zone.FindFile(Id)) { bNew = Add(TEXT("File"), Id); Receipt = File->Name + TEXT("  -  Field File"); }
		break;
	case EPWMasteryEvent::DistrictEntered:
		if (const FPWMasteryPlace* Place = Zone.FindDistrict(Id)) { bNew = Add(TEXT("Visit"), Id); Receipt = Place->Name + TEXT("  -  district visited"); }
		break;
	case EPWMasteryEvent::PlaqueViewed:
		if (const FPWMasteryPlace* Place = Zone.FindPlaque(Id)) { bNew = Add(TEXT("Read"), Id); Receipt = Place->Site + TEXT("  -  plaque read"); }
		break;
	case EPWMasteryEvent::RegionalArcCommitted:
		if (Zone.Arcs.Contains(Id)) { bNew = Add(TEXT("Arc"), Id); Receipt = FString::Printf(TEXT("Story %s  -  complete"), *Id.ToString()); }
		break;
	case EPWMasteryEvent::SignatureCommitted:
		if (Id == Zone.Signature) { bNew = Add(TEXT("SignatureDone")); }
		break;
	case EPWMasteryEvent::SignatureResumed:
		if (Id == Zone.Signature) { bNew = Add(TEXT("Continue")); }
		break;
	}
	if (!bNew)
	{
		return false;
	}
	// The first receipt in a zone pins the edition this hero is held to, and opens the zone's page.
	bool bOpened = false;
	if (!Work.Receipts.Contains(Key(Z, TEXT("Opened"))))
	{
		Add(TEXT("Opened"));
		Add(TEXT("Edition"), FName(*FString::FromInt(Zone.Edition)));
		bOpened = true;
	}
	// Every finished story restores its chapters of the timeline: never a plaque, never a pickup.
	int32 Restored = 0;
	for (const FPWMasteryHistory& Chapter : Zone.History)
	{
		if (Work.Receipts.Contains(Key(Z, TEXT("Arc"), Chapter.Arc)) && Add(TEXT("History"), Chapter.Chapter)) { ++Restored; }
	}
	const FPWMasteryView Before = View(Zone, State);
	FPWMasteryView After = View(Zone, Work);
	TArray<FString> Earned;
	for (int32 i = 0; i < EPWSeal::Num; ++i)
	{
		if (After.bSeal[i] && Add(TEXT("Seal"), FName(SealName(i))) && !Before.bSeal[i]) { Earned.Add(SealName(i)); }
	}
	// All four, and only all four, open the signature story; once open it never shuts.
	bool bUnlocked = false;
	if (After.bSeal[0] && After.bSeal[1] && After.bSeal[2] && After.bSeal[3] && Add(TEXT("Available")))
	{
		bUnlocked = true;
		// One invitation, unless the hero is already inside or through.
		if (!Work.Receipts.Contains(Key(Z, TEXT("Continue"))) && !Work.Receipts.Contains(Key(Z, TEXT("SignatureDone")))) { Add(TEXT("Invite")); }
	}
	bool bMastered = false;
	if (Work.Receipts.Contains(Key(Z, TEXT("Available"))) && Work.Receipts.Contains(Key(Z, TEXT("SignatureDone"))) && Add(TEXT("Master")))
	{
		bMastered = true;
		// One entitlement for each part of the reward, so a part that could not be handed over can be later.
		Add(TEXT("Reward"), FName(TEXT("Title")));
	}
	State = Work;
	After = View(Zone, State);

	if (bOpened) { Says.Add(FString::Printf(TEXT("%s  -  Field log opened  -  [L] Journal"), *Zone.MasterTitle.Replace(TEXT("Master of "), TEXT("")))); }
	if (!Receipt.IsEmpty())
	{
		const int32 Row = Event == EPWMasteryEvent::FileViewed ? EPWSeal::Intelligence : Event == EPWMasteryEvent::RegionalArcCommitted ? EPWSeal::Protector : EPWSeal::Explorer;
		Says.Add(FString::Printf(TEXT("%s  %d/%d"), *Receipt, After.Have[Row], After.Need[Row]));
	}
	if (Restored > 0) { Says.Add(FString::Printf(TEXT("History restored  -  %d chapter%s  %d/%d"), Restored, Restored == 1 ? TEXT("") : TEXT("s"), After.Have[EPWSeal::Historian], After.Need[EPWSeal::Historian])); }
	for (const FString& Seal : Earned) { Says.Add(FString::Printf(TEXT("%s seal earned"), *Seal)); }
	if (bUnlocked) { Says.Add(FString::Printf(TEXT("Four seals earned  -  %s is open to you"), *Zone.SignatureName)); }
	if (bMastered) { Says.Add(FString::Printf(TEXT("%s"), *Zone.MasterTitle)); }
	return true;
}

bool UPWMasterySubsystem::CanStartSignature(const FPWMasteryZone* Zone, const FPWMasteryState& State, FString& Why)
{
	// No manifest, or one whose gate is held off: the way in is as it always was.
	if (!Zone || !Zone->IsGateLive())
	{
		return true;
	}
	const FName Z = Zone->Zone;
	if (State.Receipts.Contains(Key(Z, TEXT("Available"))) || State.Receipts.Contains(Key(Z, TEXT("Continue"))) || State.Receipts.Contains(Key(Z, TEXT("SignatureDone"))))
	{
		return true;
	}
	const FPWMasteryView Now = View(*Zone, State);
	Why = FString::Printf(TEXT("%s is not open to you yet."), *Zone->SignatureName);
	for (int32 i = 0; i < EPWSeal::Num; ++i)
	{
		if (!Now.bSeal[i]) { Why += FString::Printf(TEXT("  %s %d/%d."), SealName(i), Now.Have[i], Now.Need[i]); }
	}
	if (!Now.Next.IsEmpty()) { Why += TEXT("  Next: ") + Now.Next; }
	return false;
}
