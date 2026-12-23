#pragma once

#include "CoreMinimal.h"

/**
 * A story arc as its writer delivers it: a folder of data (contract, missions, nodes, lines, cast, anchors, sequences,
 * evidence, ambient). This is the standard every arc is built to; "The Last Crossing" (Mercy's Reach, A01) is the first.
 *
 * The rules are the writer's own, as in the package's rehearsal script: a node offers the ways out whose conditions
 * match what has been decided so far, exactly; a fact that was never set reads "unset"; taking a way out sets its
 * facts once. Nothing here reads prose as a condition, and nothing here touches the world: the stage does that.
 */
struct FPWArcEdge
{
	FName Id;
	FString Action;
	FString Label;
	FName To;
	TMap<FString, FString> Set;
	TMap<FString, FString> When;
};

struct FPWArcNode
{
	FName Id;
	FName Mission;
	FName Anchor;
	FString Kind;
	FString Objective;
	FName Sequence;
	TArray<FName> Lines;
	TArray<FPWArcEdge> Edges;
};

struct FPWArcLine
{
	FString Speaker;
	FString Text;
	TMap<FString, FString> When;
};

struct FPWArcCut
{
	float At = 0.f;
	/** The lens the writer asked for, in millimetres (0: not given). */
	float Lens = 0.f;
};

struct FPWArcSequence
{
	FName Id;
	FString Name;
	float Seconds = 0.f;
	TArray<FPWArcCut> Cuts;
};

struct FPWArcMission
{
	FName Id;
	FString Title;
	FString Goal;
	FString Journal;
	FString Reward;
};

struct FPWArcEvidence
{
	FName Id;
	FName Node;
	FString Title;
	FString Copy;
};

struct FPWArcAmbient
{
	FName Anchor;
	FString Trigger;
	FName Line;
};

/** Where one hero is in an arc. */
struct FPWArcState
{
	FName Node;
	TMap<FString, FString> Facts;
	TArray<FName> Completed;
	TArray<FName> Evidence;
	/** Milliseconds left on the clock; below zero when no clock was ever started. */
	int32 RemainingMs = -1;

	bool IsDone() const { return Node == FName(TEXT("(END)")); }
	FString Get(const FString& Key) const { const FString* Found = Facts.Find(Key); return Found ? *Found : FString(TEXT("unset")); }
};

class PARAGONWORLD_API FPWStoryArc
{
public:
	/** Reads the package's Data folder. False, with the reasons, when anything in it does not hold together. */
	bool Load(const FString& DataDir, TArray<FString>& OutErrors);
	bool IsLoaded() const { return Nodes.Num() > 0; }

	FName Arc;
	FName Zone;
	FName Start;
	int32 Seconds = 0;
	FName TimeoutTo;
	TSet<FName> TimerNodes;
	TMap<FString, FString> ExpiryDefault;
	TArray<FName> MissionIds;
	TArray<FName> FollowOn;

	TArray<FPWArcNode> Nodes;
	TMap<FName, FPWArcLine> Lines;
	TMap<FName, FPWArcSequence> Sequences;
	TArray<FPWArcMission> Missions;
	TArray<FPWArcEvidence> Evidence;
	TArray<FPWArcAmbient> Ambient;
	/** Speaker key to name ("J" to "June Vale"). */
	TMap<FString, FString> Cast;
	TArray<FName> Anchors;

	const FPWArcNode* FindNode(FName Id) const;
	const FPWArcMission* FindMission(FName Id) const;

	static bool Matches(const FPWArcState& State, const TMap<FString, FString>& When);
	/** The ways out of the hero's node that are open to them now. */
	TArray<const FPWArcEdge*> Available(const FPWArcState& State) const;
	/** The node the hero is at runs down the clock (a timed node, and the hero chose the clock). */
	bool IsTimed(const FPWArcState& State) const;
	/** Takes a way out. False when it is not one of the open ones. */
	bool Advance(FPWArcState& State, const FPWArcEdge& Edge) const;
	/** The clock ran out at a timed node. */
	void Expire(FPWArcState& State) const;
	/** The lines of a node this hero hears, in order. */
	TArray<FName> Heard(const FPWArcState& State, const FPWArcNode& Node) const;

	/** The saved hero's record of this arc: written into, and read back from, the hero's story facts under a prefix. */
	void Write(const FPWArcState& State, const FString& Prefix, TMap<FName, FString>& Facts) const;
	bool Read(const FString& Prefix, const TMap<FName, FString>& Facts, FPWArcState& OutState) const;

	/** Walks every way through the arc, as the package's own rehearsal does. */
	struct FAudit
	{
		int32 Nodes = 0;
		int32 Edges = 0;
		int32 Lines = 0;
		int32 States = 0;
		int32 Expiries = 0;
		int32 Endings = 0;
		TArray<FString> Faults;
	};
	FAudit Audit(const TArray<FString>& EndingKeys) const;
};
