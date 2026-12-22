#include "Core/PWLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/MeshComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "GameFramework/Actor.h"
#include "ChaosClothAsset/ClothComponent.h"
#include "ChaosClothAsset/ClothAssetBase.h"

int32 PWLook::Paint(USkeletalMeshComponent* Mesh, const TArray<FPWColorChange>& Colors)
{
	if (!Mesh || !Mesh->GetSkeletalMeshAsset())
	{
		return 0;
	}
	return Tint(Mesh, Colors, TArray<FPWScalarChange>(), TArray<FPWMaterialChange>());
}

int32 PWLook::Tint(UMeshComponent* Mesh, const TArray<FPWColorChange>& Colors, const TArray<FPWScalarChange>& Scalars, const TArray<FPWMaterialChange>& Materials)
{
	if (!Mesh)
	{
		return 0;
	}
	Mesh->EmptyOverrideMaterials(); // back to the model's own materials first, so looks never pile up
	int32 Painted = 0;
	const TArray<FName> SlotNames = Mesh->GetMaterialSlotNames();
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials() && Colors.Num() + Scalars.Num() + Materials.Num() > 0; ++Slot)
	{
		const FString SlotName = SlotNames.IsValidIndex(Slot) ? SlotNames[Slot].ToString() : FString();
		bool bSwapped = false;
		for (const FPWMaterialChange& Swap : Materials)
		{
			if (!Swap.Part.IsEmpty() && SlotName == Swap.Part)
			{
				if (UMaterialInterface* Other = Swap.Material.LoadSynchronous())
				{
					Mesh->SetMaterial(Slot, Other);
					bSwapped = true;
				}
			}
		}
		UMaterialInterface* Material = Mesh->GetMaterial(Slot);
		if (!Material)
		{
			continue;
		}
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		Material->GetAllVectorParameterInfo(Infos, Ids);
		UMaterialInstanceDynamic* Dynamic = nullptr;
		if (Scalars.Num() > 0)
		{
			TArray<FMaterialParameterInfo> Numbers;
			Material->GetAllScalarParameterInfo(Numbers, Ids);
			for (const FPWScalarChange& Change : Scalars)
			{
				if (!Change.Part.IsEmpty() && !SlotName.Contains(Change.Part))
				{
					continue;
				}
				for (const FMaterialParameterInfo& Info : Numbers)
				{
					if (Info.Name == Change.Parameter)
					{
						if (!Dynamic)
						{
							Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Material);
						}
						if (Dynamic)
						{
							Dynamic->SetScalarParameterValueByInfo(Info, Change.Value);
						}
					}
				}
			}
		}
		for (const FPWColorChange& Change : Colors)
		{
			if (!Change.Part.IsEmpty() && !SlotName.Contains(Change.Part))
			{
				continue;
			}
			for (const FMaterialParameterInfo& Info : Infos)
			{
				if (Info.Name == Change.Parameter)
				{
					if (!Dynamic)
					{
						Dynamic = Mesh->CreateDynamicMaterialInstance(Slot, Material);
					}
					if (Dynamic)
					{
						Dynamic->SetVectorParameterValueByInfo(Info, Change.Color);
					}
				}
			}
		}
		Painted += (Dynamic || bSwapped) ? 1 : 0;
	}
	return Painted;
}

static bool GPWClothOn = true;
static bool GPWClothRead = false;

bool PWLook::IsClothOn()
{
	if (!GPWClothRead)
	{
		GPWClothRead = true;
		GPWClothOn = !FParse::Param(FCommandLine::Get(), TEXT("PWNoCloth"));
	}
	return GPWClothOn;
}

void PWLook::SetClothOn(bool bOn)
{
	GPWClothRead = true;
	GPWClothOn = bOn;
}

int32 PWLook::Assemble(USkeletalMeshComponent* Mesh, const FPWCharacterVisual& Visual)
{
	if (!Mesh)
	{
		return 0;
	}
	// The pieces of the look before this one go, this one's come.
	static const FName PieceTag(TEXT("PWLookPiece"));
	const TArray<TObjectPtr<USceneComponent>> Attached = Mesh->GetAttachChildren(); // (a copy: destroying changes the list)
	for (USceneComponent* Child : Attached)
	{
		if (Child && Child->ComponentHasTag(PieceTag))
		{
			Child->DestroyComponent();
		}
	}
	Tint(Mesh, Visual.Colors, Visual.Scalars, Visual.Materials);
	Mesh->ClearMorphTargets();
	for (const FPWMorph& Morph : Visual.Morphs)
	{
		Mesh->SetMorphTarget(Morph.Name, Morph.Value);
	}

	AActor* Owner = Mesh->GetOwner();
	if (!Owner || !Mesh->GetSkeletalMeshAsset())
	{
		return 0;
	}
	int32 Pieces = 0;
	for (const FPWBodyPart& Part : Visual.Parts)
	{
		USkinnedMeshComponent* Made = nullptr;
		UChaosClothAssetBase* Cloth = (IsClothOn() && !Part.Cloth.IsNull()) ? Cast<UChaosClothAssetBase>(Part.Cloth.LoadSynchronous()) : nullptr;
		USkeletalMesh* Stiff = Cloth ? nullptr : Part.Mesh.LoadSynchronous();
		if (Cloth)
		{
			UChaosClothComponent* Soft = NewObject<UChaosClothComponent>(Owner);
			Soft->SetupAttachment(Mesh);
			Soft->RegisterComponent();
			Soft->SetAsset(Cloth);
			Made = Soft;
		}
		else if (Stiff)
		{
			USkeletalMeshComponent* Piece = NewObject<USkeletalMeshComponent>(Owner);
			Piece->SetupAttachment(Mesh);
			Piece->RegisterComponent();
			Piece->SetSkeletalMeshAsset(Stiff);
			Made = Piece;
		}
		if (!Made)
		{
			continue;
		}
		Made->ComponentTags.Add(PieceTag);
		Made->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// (Each piece keeps bounds of its own: the main piece is often only a head, and boots must not vanish when it leaves the picture.)
		Made->SetLeaderPoseComponent(Mesh);
		Made->SetCastShadow(Mesh->CastShadow);
		if (Part.DrawDistance > 0.f)
		{
			Made->SetCullDistance(Part.DrawDistance);
		}
		Tint(Made, Visual.Colors, Visual.Scalars, Visual.Materials);
		++Pieces;
	}
	for (const FPWAttachment& Thing : Visual.Attachments)
	{
		USkeletalMesh* Model = Thing.Mesh.LoadSynchronous();
		if (!Model)
		{
			continue;
		}
		USkeletalMeshComponent* Held = NewObject<USkeletalMeshComponent>(Owner);
		Held->ComponentTags.Add(PieceTag);
		Held->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Held->SetupAttachment(Mesh, Thing.Bone);
		Held->RegisterComponent();
		Held->SetSkeletalMeshAsset(Model);
		Held->SetRelativeTransform(FTransform(Thing.Turn, Thing.Offset, FVector(Thing.Scale)));
		if (UAnimSequenceBase* Anim = Cast<UAnimSequenceBase>(Thing.Anim.LoadSynchronous()))
		{
			Held->PlayAnimation(Anim, true);
		}
		Tint(Held, Visual.Colors, Visual.Scalars, Visual.Materials);
		++Pieces;
	}
	return Pieces;
}

int32 PWLook::Hide(USkeletalMeshComponent* Mesh, const TArray<FName>& Bones)
{
	int32 Hidden = 0;
	for (const FName& Bone : Bones)
	{
		if (Mesh && Mesh->GetBoneIndex(Bone) != INDEX_NONE)
		{
			Mesh->HideBoneByName(Bone, PBO_None);
			++Hidden;
		}
	}
	return Hidden;
}

int32 PWLook::Wear(USkeletalMeshComponent* Mesh, const FPWCostume& Look, float BaseScale)
{
	if (!Mesh)
	{
		return 0;
	}
	if (USkeletalMesh* Model = Look.Mesh.LoadSynchronous())
	{
		if (Mesh->GetSkeletalMeshAsset() != Model)
		{
			Mesh->SetSkeletalMeshAsset(Model);
		}
	}
	Mesh->SetRelativeScale3D(FVector(BaseScale * FMath::Clamp(Look.Scale, 0.5f, 2.f)));
	Hide(Mesh, Look.HideBones);
	int32 Painted = Paint(Mesh, Look.Colors);

	if (const USkeletalMesh* Model = Mesh->GetSkeletalMeshAsset())
	{
		const FSkeletalMeshRenderData* Render = Model->GetResourceForRendering();
		const TArray<FName> Slots = Mesh->GetMaterialSlotNames();
		for (int32 LOD = 0; Render && LOD < Render->LODRenderData.Num(); ++LOD)
		{
			Mesh->ShowAllMaterialSections(LOD);
			const auto& Sections = Render->LODRenderData[LOD].RenderSections;
			for (int32 i = 0; i < Sections.Num(); ++i)
			{
				const int32 Slot = Sections[i].MaterialIndex;
				const FString Name = Slots.IsValidIndex(Slot) ? Slots[Slot].ToString() : FString();
				if (Look.HideParts.ContainsByPredicate([&Name](const FString& Part) { return Name.Contains(Part); }))
				{
					Mesh->ShowMaterialSection(Slot, i, false, LOD);
				}
			}
		}
	}

	// The pieces of the look before this one go, this one's come.
	static const FName ExtraTag(TEXT("PWLookExtra"));
	const TArray<TObjectPtr<USceneComponent>> Attached = Mesh->GetAttachChildren(); // (a copy: destroying changes the list)
	for (USceneComponent* Child : Attached)
	{
		if (Child && Child->ComponentHasTag(ExtraTag))
		{
			Child->DestroyComponent();
		}
	}
	for (const TSoftObjectPtr<USkeletalMesh>& Extra : Look.Extras)
	{
		USkeletalMesh* Piece = Extra.LoadSynchronous();
		if (!Piece || !Mesh->GetOwner())
		{
			continue;
		}
		USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(Mesh->GetOwner());
		Part->ComponentTags.Add(ExtraTag);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		const bool bShared = Mesh->GetSkeletalMeshAsset() && Piece->GetSkeleton() == Mesh->GetSkeletalMeshAsset()->GetSkeleton();
		Part->SetupAttachment(Mesh, bShared ? NAME_None : Look.ExtraSocket);
		Part->RegisterComponent();
		Part->SetSkeletalMeshAsset(Piece);
		if (bShared)
		{
			Part->SetLeaderPoseComponent(Mesh);
		}
		Painted += Paint(Part, Look.Colors);
	}
	return Painted;
}

int32 PWLook::PickByName(const FString& Name, const TArray<FPWCostume>& Looks)
{
	for (int32 i = 0; i < Looks.Num(); ++i)
	{
		if (Looks[i].Names.Contains(Name))
		{
			return i;
		}
	}
	return Looks.Num() > 0 ? int32(FCrc::StrCrc32(*Name) % uint32(Looks.Num())) : -1;
}
