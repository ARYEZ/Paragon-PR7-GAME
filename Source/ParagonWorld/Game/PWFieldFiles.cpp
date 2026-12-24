#include "Game/PWFieldFiles.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ParagonWorld.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const int32 FieldLevels = 5;
	/** Zones whose mastery counted a file before the files had levels of their own. */
	const TCHAR* const FieldLegacyZones[] = { TEXT("Canyon"), TEXT("Xenolith") };
}

void UPWFieldFileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Parse(FPaths::ProjectConfigDir() / TEXT("FieldFiles"), Records, Errors);
	for (const FString& Error : Errors) { UE_LOG(LogParagonWorld, Warning, TEXT("Field Files: %s"), *Error); }
	UE_LOG(LogParagonWorld, Display, TEXT("Field Files: %d records read"), Records.Num());
}

UPWFieldFileSubsystem* UPWFieldFileSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UPWFieldFileSubsystem>() : nullptr;
}

bool UPWFieldFileSubsystem::Parse(const FString& Dir, TArray<FPWFieldRecord>& Out, TArray<FString>& OutErrors) const
{
	Out.Reset();
	FString Text;
	TArray<TSharedPtr<FJsonValue>> List;
	if (!FFileHelper::LoadFileToString(Text, *(Dir / TEXT("manifest.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), List))
	{
		OutErrors.Add(TEXT("the list of files (manifest.json) is missing or cannot be read"));
		return false;
	}
	TSet<FName> Seen;
	for (const TSharedPtr<FJsonValue>& Entry : List)
	{
		const TSharedPtr<FJsonObject>* Listed = nullptr;
		if (!Entry.IsValid() || !Entry->TryGetObject(Listed)) { continue; }
		const FString Path = (*Listed)->GetStringField(TEXT("data"));
		TSharedPtr<FJsonObject> From;
		if (!FFileHelper::LoadFileToString(Text, *(Dir / Path)) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), From) || !From.IsValid())
		{
			OutErrors.Add(FString::Printf(TEXT("%s is missing or cannot be read"), *Path));
			continue;
		}
		FPWFieldRecord Record;
		Record.Label = FName(*From->GetStringField(TEXT("id")));
		Record.Canonical = FName(*From->GetStringField(TEXT("canonicalId")));
		Record.Name = From->GetStringField(TEXT("name"));
		Record.Faction = From->GetStringField(TEXT("faction"));
		Record.Division = From->GetStringField(TEXT("division"));
		From->TryGetStringField(TEXT("zone"), Record.Zone);
		// The last line is signed from the zone, or from the case the file belongs to when it has no zone yet.
		Record.SignedAt = Record.Zone;
		if (Record.SignedAt.IsEmpty()) { From->TryGetStringField(TEXT("case"), Record.SignedAt); }
		// (Paths in a record are from its faction's folder; the manifest's are from the root.)
		(*Listed)->TryGetStringField(TEXT("portrait"), Record.Portrait);
		(*Listed)->TryGetStringField(TEXT("card"), Record.Card);
		From->TryGetStringField(TEXT("quoteBy"), Record.QuoteBy);
		(*Listed)->TryGetStringField(TEXT("alias"), Record.Alias);
		FString Introduced;
		if ((*Listed)->TryGetStringField(TEXT("introducedAt"), Introduced)) { Record.IntroducedAt = FName(*Introduced); }
		FString ForZone;
		if ((*Listed)->TryGetStringField(TEXT("masteryZone"), ForZone)) { Record.MasteryZone = FName(*ForZone); }
		const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
		if (From->TryGetArrayField(TEXT("fields"), Rows))
		{
			for (const TSharedPtr<FJsonValue>& Each : *Rows)
			{
				const TArray<TSharedPtr<FJsonValue>>& Row = Each->AsArray();
				if (Row.Num() == 3) { Record.Rows.Add({ Row[0]->AsString(), Row[1]->AsString(), int32(Row[2]->AsNumber()) }); }
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* Tiers = nullptr;
		if (From->TryGetArrayField(TEXT("tiers"), Tiers))
		{
			for (const TSharedPtr<FJsonValue>& Each : *Tiers)
			{
				const TArray<TSharedPtr<FJsonValue>>& Tier = Each->AsArray();
				if (Tier.Num() == 3) { Record.Tiers.Add({ Tier[0]->AsString(), Tier[1]->AsString(), Tier[2]->AsString() }); }
			}
		}
		if (Record.Label.IsNone() || Record.Canonical.IsNone() || Record.Name.IsEmpty() || Record.Tiers.Num() != FieldLevels || Record.Rows.Num() == 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s is not a whole record"), *Path));
			continue;
		}
		if (Seen.Contains(Record.Canonical)) { OutErrors.Add(FString::Printf(TEXT("%s keeps its progress under an id another file uses"), *Path)); continue; }
		Seen.Add(Record.Canonical);
		Out.Add(MoveTemp(Record));
	}
	return OutErrors.Num() == 0;
}

const FPWFieldRecord* UPWFieldFileSubsystem::FindByName(const FString& Name) const
{
	return Name.IsEmpty() ? nullptr : Records.FindByPredicate([&Name](const FPWFieldRecord& Each) { return Each.Name.Equals(Name, ESearchCase::IgnoreCase); });
}

const FPWFieldRecord* UPWFieldFileSubsystem::FindByCanonical(FName Canonical) const
{
	return Canonical.IsNone() ? nullptr : Records.FindByPredicate([Canonical](const FPWFieldRecord& Each) { return Each.Canonical == Canonical; });
}

FName UPWFieldFileSubsystem::Key(FName Canonical, int32 Level)
{
	return FName(*FString::Printf(TEXT("FF.%s.%d"), *Canonical.ToString(), Level));
}

int32 UPWFieldFileSubsystem::LevelOf(const TSet<FName>& Receipts, const FPWFieldRecord& Record)
{
	bool bKnown = Receipts.Contains(Key(Record.Canonical, 1));
	for (const TCHAR* Zone : FieldLegacyZones)
	{
		bKnown = bKnown || Receipts.Contains(FName(*FString::Printf(TEXT("ZM.%s.File.%s"), Zone, *Record.Canonical.ToString())));
	}
	if (!bKnown)
	{
		return 0;
	}
	int32 Level = 1;
	// The last level asks for nothing of its own: it is the four records together.
	while (Level < FieldLevels - 1 && Receipts.Contains(Key(Record.Canonical, Level + 1))) { ++Level; }
	return Level == FieldLevels - 1 ? FieldLevels : Level;
}

bool UPWFieldFileSubsystem::Grant(TSet<FName>& Receipts, const FPWFieldRecord& Record, int32 Level)
{
	if (Level < 1 || Level >= FieldLevels)
	{
		return false;
	}
	bool bAlready = false;
	Receipts.Add(Key(Record.Canonical, Level), &bAlready);
	return !bAlready;
}

FPWFieldView UPWFieldFileSubsystem::Compose(const FPWFieldRecord& Record, int32 Level)
{
	FPWFieldView View;
	View.Level = FMath::Clamp(Level, 0, FieldLevels);
	if (View.Level == 0 || Record.Tiers.Num() != FieldLevels)
	{
		return View;
	}
	for (const FPWFieldRow& Row : Record.Rows)
	{
		// A line above the hero's level is named and left blank, so that the card keeps its shape and tells nothing.
		View.Rows.Add(Row.Label + TEXT(":  ") + (Row.MinLevel <= View.Level ? Row.Value : FString(TEXT("not yet on record"))));
	}
	// Identified, until what was investigated takes its place.
	View.Body = Record.Tiers[View.Level >= 3 ? 2 : 0].Copy;
	if (View.Level >= 2 && Record.bCueVerified) { View.Intel = Record.Tiers[1].Copy; }
	if (View.Level >= 4) { View.Sealed = Record.Tiers[3].Copy; }
	if (View.Level >= FieldLevels)
	{
		View.Signed = FString::Printf(TEXT("\"%s\"  -  %s%s%s"), *Record.Tiers[4].Copy, Record.QuoteBy.IsEmpty() ? *Record.Name : *Record.QuoteBy, Record.SignedAt.IsEmpty() ? TEXT("") : TEXT(", "), *Record.SignedAt);
	}
	return View;
}

UTexture2D* UPWFieldFileSubsystem::GetCard(const FPWFieldRecord& Record)
{
	const FName Slot(*(Record.Label.ToString() + TEXT(".card")));
	if (const TObjectPtr<UTexture2D>* Held = Portraits.Find(Slot))
	{
		return Held->Get();
	}
	const FString Path = FPaths::ProjectContentDir() / TEXT("PW/UI/FieldFiles") / Record.Card;
	UTexture2D* Art = !Record.Card.IsEmpty() && FPaths::FileExists(Path) ? FImageUtils::ImportFileAsTexture2D(Path) : nullptr;
	Portraits.Add(Slot, Art);
	return Art;
}

UTexture2D* UPWFieldFileSubsystem::GetPortrait(const FPWFieldRecord& Record, bool bFullColour)
{
	const FName Slot(*(Record.Label.ToString() + (bFullColour ? TEXT(".colour") : TEXT(".muted"))));
	if (const TObjectPtr<UTexture2D>* Held = Portraits.Find(Slot))
	{
		return Held->Get();
	}
	UTexture2D* Art = nullptr;
	const FString Path = FPaths::ProjectContentDir() / TEXT("PW/UI/FieldFiles") / Record.Portrait;
	FImage Picture;
	if (!Record.Portrait.IsEmpty() && FPaths::FileExists(Path) && FImageUtils::LoadImage(*Path, Picture))
	{
		Picture.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		if (!bFullColour)
		{
			// Most of the colour is held back until the file is complete.
			for (FColor& Pixel : Picture.AsBGRA8())
			{
				const int32 Grey = (Pixel.R * 30 + Pixel.G * 59 + Pixel.B * 11) / 100;
				Pixel.R = uint8((Pixel.R + Grey * 4) / 5);
				Pixel.G = uint8((Pixel.G + Grey * 4) / 5);
				Pixel.B = uint8((Pixel.B + Grey * 4) / 5);
			}
		}
		Art = FImageUtils::CreateTexture2DFromImage(Picture);
	}
	// (Remembered when missing too: the file is not looked for on every frame of the card.)
	Portraits.Add(Slot, Art);
	return Art;
}
