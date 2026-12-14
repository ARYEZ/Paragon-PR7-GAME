#include "Core/PWLook.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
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
	return Paint(Mesh, Look.Colors);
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
