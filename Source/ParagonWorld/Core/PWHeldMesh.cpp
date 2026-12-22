#include "Core/PWHeldMesh.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UPWHeldMesh::SetAnims(UAnimSequenceBase* InRest, UAnimSequenceBase* InAction)
{
	RestAnim = InRest;
	Action = InAction;
	Rest();
}

void UPWHeldMesh::PlayAction()
{
	if (!Action || !GetWorld())
	{
		return;
	}
	bInAction = true;
	PlayAnimation(Action, false);
	GetWorld()->GetTimerManager().SetTimer(RestTimer, this, &UPWHeldMesh::Rest, FMath::Max(Action->GetPlayLength(), 0.05f), false);
}

void UPWHeldMesh::ShowActionAt(float Seconds)
{
	if (Action)
	{
		PlayAnimation(Action, false);
		SetPosition(FMath::Clamp(Seconds, 0.f, Action->GetPlayLength()), false);
		SetPlayRate(0.f);
	}
}

void UPWHeldMesh::Rest()
{
	bInAction = false;
	if (RestAnim)
	{
		PlayAnimation(RestAnim, true);
	}
	else if (Action)
	{
		// (Nothing to loop: it waits at the start of its action.)
		PlayAnimation(Action, false);
		SetPosition(0.f, false);
		SetPlayRate(0.f);
	}
}
