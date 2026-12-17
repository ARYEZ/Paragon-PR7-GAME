#include "Core/PWLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"

int32 PWLook::Paint(USkeletalMeshComponent* Mesh, const TArray<FPWColorChange>& Colors)
{
	if (!Mesh || !Mesh->GetSkeletalMeshAsset())
	{
		return 0;
	}
	Mesh->EmptyOverrideMaterials(); // back to the model's own materials first, so looks never pile up
	int32 Painted = 0;
	const TArray<FName> SlotNames = Mesh->GetMaterialSlotNames();
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials() && Colors.Num() > 0; ++Slot)
	{
		UMaterialInterface* Material = Mesh->GetMaterial(Slot);
		if (!Material)
		{
			continue;
		}
		TArray<FMaterialParameterInfo> Infos;
		TArray<FGuid> Ids;
		Material->GetAllVectorParameterInfo(Infos, Ids);
		const FString SlotName = SlotNames.IsValidIndex(Slot) ? SlotNames[Slot].ToString() : FString();
		UMaterialInstanceDynamic* Dynamic = nullptr;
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
		Painted += Dynamic ? 1 : 0;
	}
	return Painted;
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
