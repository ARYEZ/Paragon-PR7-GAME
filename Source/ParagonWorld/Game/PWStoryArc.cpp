#include "Game/PWStoryArc.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// The data ends at "END" and also has a scene called "end". Unreal's names ignore capitals, so the ending is kept
	// under a name no scene can have, and is "END" again only in the text that is read and saved.
	const FName ArcEnd(TEXT("(END)"));
	const TCHAR* const ArcEndText = TEXT("END");
	FName NodeName(const FString& Text) { return Text.Equals(ArcEndText, ESearchCase::CaseSensitive) ? ArcEnd : FName(*Text); }

	bool ReadJson(const FString& Path, TSharedPtr<FJsonValue>& Out, TArray<FString>& Errors)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			Errors.Add(FString::Printf(TEXT("%s is not there"), *FPaths::GetCleanFilename(Path)));
			return false;
		}
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Out) || !Out.IsValid())
		{
			Errors.Add(FString::Printf(TEXT("%s cannot be read"), *FPaths::GetCleanFilename(Path)));
			return false;
		}
		return true;
	}

	void ReadMap(const TSharedPtr<FJsonObject>& From, const TCHAR* Field, TMap<FString, FString>& Out)
	{
		const TSharedPtr<FJsonObject>* Found = nullptr;
		if (From.IsValid() && From->TryGetObjectField(Field, Found))
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Each : (*Found)->Values) { Out.Add(Each.Key, Each.Value->AsString()); }
		}
	}

	TArray<FName> ReadNames(const TSharedPtr<FJsonObject>& From, const TCHAR* Field)
	{
		TArray<FName> Out;
		const TArray<TSharedPtr<FJsonValue>>* Found = nullptr;
		if (From.IsValid() && From->TryGetArrayField(Field, Found))
		{
			for (const TSharedPtr<FJsonValue>& Each : *Found) { Out.Add(FName(*Each->AsString())); }
		}
		return Out;
	}

	FString Text(const TSharedPtr<FJsonObject>& From, const TCHAR* Field)
	{
		FString Out;
		if (From.IsValid()) { From->TryGetStringField(Field, Out); }
		return Out;
	}

	/** A hero's whole position, as one string, for the walk through every way. */
	FString Fingerprint(const FPWArcState& State)
	{
		TArray<FString> Parts;
		for (const TPair<FString, FString>& Fact : State.Facts) { Parts.Add(Fact.Key + TEXT("=") + Fact.Value); }
		Parts.Sort();
		FString Done;
		for (const FName Mission : State.Completed) { Done += Mission.ToString() + TEXT(","); }
		return FString::Printf(TEXT("%s|%s|%s|%d"), *State.Node.ToString(), *FString::Join(Parts, TEXT(";")), *Done, State.RemainingMs);
	}
}

bool FPWStoryArc::Load(const FString& DataDir, TArray<FString>& OutErrors)
{
	*this = FPWStoryArc();
	TSharedPtr<FJsonValue> Contract, NodeRows, LineRows, CastRows, AnchorRows, SequenceRows, MissionRows, EvidenceRows, AmbientRows;
	bool bRead = ReadJson(DataDir / TEXT("contract.json"), Contract, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("nodes.json"), NodeRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("lines.json"), LineRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("cast.json"), CastRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("anchors.json"), AnchorRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("sequences.json"), SequenceRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("missions.json"), MissionRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("evidence.json"), EvidenceRows, OutErrors);
	bRead &= ReadJson(DataDir / TEXT("ambient.json"), AmbientRows, OutErrors);
	if (!bRead)
	{
		return false;
	}

	const TSharedPtr<FJsonObject> Terms = Contract->AsObject();
	Arc = FName(*Text(Terms, TEXT("arc")));
	Zone = FName(*Text(Terms, TEXT("zone")));
	Start = FName(*Text(Terms, TEXT("start")));
	TimeoutTo = FName(*Text(Terms, TEXT("timeoutTo")));
	Seconds = Terms.IsValid() ? int32(Terms->GetNumberField(TEXT("seconds"))) : 0;
	TimerNodes.Append(ReadNames(Terms, TEXT("timerNodes")));
	MissionIds = ReadNames(Terms, TEXT("missionIDs"));
	FollowOn = ReadNames(Terms, TEXT("followOn"));
	ReadMap(Terms, TEXT("expiryDefault"), ExpiryDefault);

	for (const TSharedPtr<FJsonValue>& Row : CastRows->AsArray())
	{
		const TSharedPtr<FJsonObject> Person = Row->AsObject();
		Cast.Add(Text(Person, TEXT("key")), Text(Person, TEXT("name")));
	}
	for (const TSharedPtr<FJsonValue>& Row : AnchorRows->AsArray()) { Anchors.Add(FName(*Text(Row->AsObject(), TEXT("key")))); }
	for (const TSharedPtr<FJsonValue>& Row : LineRows->AsArray())
	{
		const TSharedPtr<FJsonObject> From = Row->AsObject();
		FPWArcLine Line;
		Line.Speaker = Text(From, TEXT("speaker"));
		Line.Text = Text(From, TEXT("text"));
		ReadMap(From, TEXT("when"), Line.When);
		const FName Id(*Text(From, TEXT("id")));
		if (Lines.Contains(Id)) { OutErrors.Add(FString::Printf(TEXT("line %s is there twice"), *Id.ToString())); }
		if (!Cast.Contains(Line.Speaker)) { OutErrors.Add(FString::Printf(TEXT("line %s is spoken by nobody in the cast"), *Id.ToString())); }
		Lines.Add(Id, Line);
	}
	for (const TSharedPtr<FJsonValue>& Row : SequenceRows->AsArray())
	{
		const TSharedPtr<FJsonObject> From = Row->AsObject();
		FPWArcSequence Sequence;
		Sequence.Id = FName(*Text(From, TEXT("id")));
		Sequence.Name = Text(From, TEXT("name"));
		Sequence.Seconds = float(From->GetNumberField(TEXT("targetSeconds")));
		const TArray<TSharedPtr<FJsonValue>>* Cuts = nullptr;
		if (From->TryGetArrayField(TEXT("cuts"), Cuts))
		{
			for (const TSharedPtr<FJsonValue>& Each : *Cuts)
			{
				FPWArcCut Cut;
				Cut.At = float(Each->AsObject()->GetNumberField(TEXT("at")));
				// ("28mm - Track behind...": the number is the lens. The rest is for whoever stages the shot.)
				Cut.Lens = FCString::Atof(*Text(Each->AsObject(), TEXT("direction")));
				Sequence.Cuts.Add(Cut);
			}
		}
		Sequences.Add(Sequence.Id, Sequence);
	}
	for (const TSharedPtr<FJsonValue>& Row : MissionRows->AsArray())
	{
		const TSharedPtr<FJsonObject> From = Row->AsObject();
		FPWArcMission Mission;
		Mission.Id = FName(*Text(From, TEXT("id")));
		Mission.Title = Text(From, TEXT("title"));
		Mission.Goal = Text(From, TEXT("goal"));
		Mission.Journal = Text(From, TEXT("journal"));
		Mission.Reward = Text(From, TEXT("reward"));
		Missions.Add(Mission);
	}
	TSet<FName> Seen;
	for (const TSharedPtr<FJsonValue>& Row : NodeRows->AsArray())
	{
		const TSharedPtr<FJsonObject> From = Row->AsObject();
		FPWArcNode Node;
		Node.Id = FName(*Text(From, TEXT("id")));
		Node.Mission = FName(*Text(From, TEXT("mission")));
		Node.Anchor = FName(*Text(From, TEXT("anchor")));
		Node.Kind = Text(From, TEXT("kind"));
		Node.Objective = Text(From, TEXT("objective"));
		const FString Sequence = Text(From, TEXT("sequence"));
		Node.Sequence = Sequence.IsEmpty() ? NAME_None : FName(*Sequence);
		Node.Lines = ReadNames(From, TEXT("lines"));
		const TArray<TSharedPtr<FJsonValue>>* Edges = nullptr;
		if (From->TryGetArrayField(TEXT("edges"), Edges))
		{
			for (const TSharedPtr<FJsonValue>& Each : *Edges)
			{
				const TSharedPtr<FJsonObject> Way = Each->AsObject();
				FPWArcEdge Edge;
				Edge.Id = FName(*Text(Way, TEXT("id")));
				Edge.Action = Text(Way, TEXT("action"));
				Edge.Label = Text(Way, TEXT("label"));
				Edge.To = NodeName(Text(Way, TEXT("to")));
				ReadMap(Way, TEXT("set"), Edge.Set);
				ReadMap(Way, TEXT("when"), Edge.When);
				Node.Edges.Add(Edge);
			}
		}
		if (Seen.Contains(Node.Id)) { OutErrors.Add(FString::Printf(TEXT("node %s is there twice"), *Node.Id.ToString())); }
		Seen.Add(Node.Id);
		if (!Anchors.Contains(Node.Anchor)) { OutErrors.Add(FString::Printf(TEXT("node %s is at a place that is not listed (%s)"), *Node.Id.ToString(), *Node.Anchor.ToString())); }
		if (!Node.Sequence.IsNone() && !Sequences.Contains(Node.Sequence)) { OutErrors.Add(FString::Printf(TEXT("node %s asks for a scene that is not listed"), *Node.Id.ToString())); }
		if (!MissionIds.Contains(Node.Mission)) { OutErrors.Add(FString::Printf(TEXT("node %s belongs to no mission"), *Node.Id.ToString())); }
		for (const FName Line : Node.Lines) { if (!Lines.Contains(Line)) { OutErrors.Add(FString::Printf(TEXT("node %s has a line that is not written (%s)"), *Node.Id.ToString(), *Line.ToString())); } }
		Nodes.Add(Node);
	}
	for (const FPWArcNode& Node : Nodes)
	{
		for (const FPWArcEdge& Edge : Node.Edges)
		{
			if (Edge.To != ArcEnd && !Seen.Contains(Edge.To)) { OutErrors.Add(FString::Printf(TEXT("%s leads nowhere (%s)"), *Edge.Id.ToString(), *Edge.To.ToString())); }
		}
	}
	for (const TSharedPtr<FJsonValue>& Row : EvidenceRows->AsArray())
	{
		const TSharedPtr<FJsonObject> From = Row->AsObject();
		FPWArcEvidence Item;
		Item.Id = FName(*Text(From, TEXT("id")));
		Item.Node = FName(*Text(From, TEXT("node")));
		Item.Title = Text(From, TEXT("title"));
		Item.Copy = Text(From, TEXT("copy"));
		if (!Seen.Contains(Item.Node)) { OutErrors.Add(FString::Printf(TEXT("evidence %s belongs to no node"), *Item.Id.ToString())); }
		Evidence.Add(Item);
	}
	for (const TSharedPtr<FJsonValue>& Row : AmbientRows->AsArray())
	{
		const TSharedPtr<FJsonObject> From = Row->AsObject();
		FPWArcAmbient Cue;
		Cue.Anchor = FName(*Text(From, TEXT("anchor")));
		Cue.Trigger = Text(From, TEXT("trigger"));
		Cue.Line = FName(*Text(From, TEXT("line")));
		if (!Lines.Contains(Cue.Line)) { OutErrors.Add(FString::Printf(TEXT("a background line is not written (%s)"), *Cue.Line.ToString())); }
		Ambient.Add(Cue);
	}
	if (!Seen.Contains(Start) || !Seen.Contains(TimeoutTo) || Missions.Num() != MissionIds.Num() || Arc.IsNone())
	{
		OutErrors.Add(TEXT("the contract does not fit the nodes and missions"));
	}
	if (OutErrors.Num() > 0)
	{
		*this = FPWStoryArc();
		return false;
	}
	return true;
}

const FPWArcNode* FPWStoryArc::FindNode(FName Id) const
{
	return Nodes.FindByPredicate([Id](const FPWArcNode& Node) { return Node.Id == Id; });
}

const FPWArcMission* FPWStoryArc::FindMission(FName Id) const
{
	return Missions.FindByPredicate([Id](const FPWArcMission& Mission) { return Mission.Id == Id; });
}

bool FPWStoryArc::Matches(const FPWArcState& State, const TMap<FString, FString>& When)
{
	for (const TPair<FString, FString>& Each : When)
	{
		if (State.Get(Each.Key) != Each.Value) { return false; }
	}
	return true;
}

TArray<const FPWArcEdge*> FPWStoryArc::Available(const FPWArcState& State) const
{
	TArray<const FPWArcEdge*> Out;
	if (const FPWArcNode* Node = FindNode(State.Node))
	{
		for (const FPWArcEdge& Edge : Node->Edges) { if (Matches(State, Edge.When)) { Out.Add(&Edge); } }
	}
	return Out;
}

bool FPWStoryArc::IsTimed(const FPWArcState& State) const
{
	return TimerNodes.Contains(State.Node) && State.Get(TEXT("clock")) == TEXT("timed");
}

bool FPWStoryArc::Advance(FPWArcState& State, const FPWArcEdge& Edge) const
{
	const FPWArcNode* From = FindNode(State.Node);
	if (!From || !Available(State).Contains(&Edge))
	{
		return false;
	}
	for (const TPair<FString, FString>& Each : Edge.Set) { State.Facts.Add(Each.Key, Each.Value); }
	// (-2: the hero chose the unhurried clock, which never runs down.)
	if (Edge.Set.Contains(TEXT("clock"))) { State.RemainingMs = State.Get(TEXT("clock")) == TEXT("timed") ? Seconds * 1000 : -2; }
	if (TimerNodes.Contains(State.Node) && !TimerNodes.Contains(Edge.To)) { State.RemainingMs = 0; }
	const FPWArcNode* To = FindNode(Edge.To);
	if (Edge.To == ArcEnd || (To && To->Mission != From->Mission)) { State.Completed.AddUnique(From->Mission); }
	State.Node = Edge.To;
	return true;
}

void FPWStoryArc::Expire(FPWArcState& State) const
{
	for (const TPair<FString, FString>& Each : ExpiryDefault)
	{
		if (!State.Facts.Contains(Each.Key)) { State.Facts.Add(Each.Key, Each.Value); }
	}
	State.RemainingMs = 0;
	State.Node = TimeoutTo;
}

TArray<FName> FPWStoryArc::Heard(const FPWArcState& State, const FPWArcNode& Node) const
{
	TArray<FName> Out;
	for (const FName Id : Node.Lines)
	{
		const FPWArcLine* Line = Lines.Find(Id);
		if (Line && Matches(State, Line->When)) { Out.Add(Id); }
	}
	return Out;
}

void FPWStoryArc::Write(const FPWArcState& State, const FString& Prefix, TMap<FName, FString>& Facts) const
{
	auto Join = [](const TArray<FName>& Names)
	{
		FString Out;
		for (const FName Name : Names) { Out += (Out.IsEmpty() ? TEXT("") : TEXT(",")) + Name.ToString(); }
		return Out;
	};
	// Only this arc's own keys are touched: whatever else the hero's record holds stays as it is.
	TArray<FName> Old;
	for (const TPair<FName, FString>& Fact : Facts) { if (Fact.Key.ToString().StartsWith(Prefix)) { Old.Add(Fact.Key); } }
	for (const FName Key : Old) { Facts.Remove(Key); }
	Facts.Add(FName(*(Prefix + TEXT("version"))), TEXT("1"));
	const FString At = State.Node.ToString();
	Facts.Add(FName(*(Prefix + TEXT("node"))), State.Node == ArcEnd ? FString(ArcEndText) : (At.Equals(ArcEndText, ESearchCase::CaseSensitive) ? At.ToLower() : At));
	Facts.Add(FName(*(Prefix + TEXT("done"))), Join(State.Completed));
	Facts.Add(FName(*(Prefix + TEXT("evidence"))), Join(State.Evidence));
	Facts.Add(FName(*(Prefix + TEXT("ms"))), FString::FromInt(State.RemainingMs));
	for (const TPair<FString, FString>& Fact : State.Facts) { Facts.Add(FName(*(Prefix + TEXT("is.") + Fact.Key)), Fact.Value); }
}

bool FPWStoryArc::Read(const FString& Prefix, const TMap<FName, FString>& Facts, FPWArcState& OutState) const
{
	const FString* At = Facts.Find(FName(*(Prefix + TEXT("node"))));
	if (!At || !(NodeName(*At) == ArcEnd || FindNode(NodeName(*At))))
	{
		return false;
	}
	OutState = FPWArcState();
	OutState.Node = NodeName(*At);
	auto Split = [&Facts, &Prefix](const TCHAR* Key, TArray<FName>& Out)
	{
		TArray<FString> Parts;
		if (const FString* Found = Facts.Find(FName(*(Prefix + Key)))) { Found->ParseIntoArray(Parts, TEXT(",")); }
		for (const FString& Part : Parts) { Out.Add(FName(*Part)); }
	};
	Split(TEXT("done"), OutState.Completed);
	Split(TEXT("evidence"), OutState.Evidence);
	if (const FString* Ms = Facts.Find(FName(*(Prefix + TEXT("ms"))))) { OutState.RemainingMs = FCString::Atoi(**Ms); }
	const FString Is = Prefix + TEXT("is.");
	for (const TPair<FName, FString>& Fact : Facts)
	{
		const FString Key = Fact.Key.ToString();
		// (Names are kept without their capitals; the writer's keys are told apart by them.)
		if (!Key.StartsWith(Is)) { continue; }
		FString Plain = Key.RightChop(Is.Len());
		for (const FPWArcNode& Node : Nodes)
		{
			for (const FPWArcEdge& Edge : Node.Edges)
			{
				for (const TPair<FString, FString>& Each : Edge.Set) { if (Each.Key.Equals(Plain, ESearchCase::IgnoreCase)) { Plain = Each.Key; } }
			}
		}
		for (const TPair<FString, FString>& Each : ExpiryDefault) { if (Each.Key.Equals(Plain, ESearchCase::IgnoreCase)) { Plain = Each.Key; } }
		OutState.Facts.Add(Plain, Fact.Value);
	}
	return true;
}

FPWStoryArc::FAudit FPWStoryArc::Audit(const TArray<FString>& EndingKeys) const
{
	FAudit Out;
	TSet<FString> Seen, Endings;
	TSet<FName> Visited, Used, HeardLines, Deadlines;
	TArray<FPWArcState> Open;
	FPWArcState First;
	First.Node = Start;
	Open.Add(First);
	while (Open.Num() > 0)
	{
		const FPWArcState State = Open.Pop();
		const FString Print = Fingerprint(State);
		if (Seen.Contains(Print)) { continue; }
		Seen.Add(Print);
		if (State.IsDone())
		{
			if (State.Completed != MissionIds) { Out.Faults.Add(TEXT("an ending is reached without every mission done")); }
			FString Ending;
			for (const FString& Key : EndingKeys) { Ending += State.Get(Key) + TEXT("/"); }
			Endings.Add(Ending);
			continue;
		}
		const FPWArcNode* Node = FindNode(State.Node);
		if (!Node) { Out.Faults.Add(TEXT("a way out leads to a node that is not there")); continue; }
		Visited.Add(Node->Id);
		HeardLines.Append(Heard(State, *Node));
		const TArray<const FPWArcEdge*> Ways = Available(State);
		if (Ways.Num() == 0) { Out.Faults.Add(FString::Printf(TEXT("%s can be a dead end"), *Node->Id.ToString())); }
		for (const FPWArcEdge* Way : Ways)
		{
			Used.Add(Way->Id);
			FPWArcState Next = State;
			Advance(Next, *Way);
			Open.Add(Next);
		}
		if (IsTimed(State))
		{
			Deadlines.Add(Node->Id);
			FPWArcState Late = State;
			Expire(Late);
			Open.Add(Late);
		}
	}
	int32 AllEdges = 0;
	TSet<FName> AllLines;
	for (const FPWArcNode& Node : Nodes) { AllEdges += Node.Edges.Num(); AllLines.Append(Node.Lines); }
	if (Visited.Num() != Nodes.Num()) { Out.Faults.Add(TEXT("some node can never be reached")); }
	if (Used.Num() != AllEdges) { Out.Faults.Add(TEXT("some way out can never be taken")); }
	if (HeardLines.Num() != AllLines.Num()) { Out.Faults.Add(TEXT("some line can never be heard")); }
	if (Deadlines.Num() != TimerNodes.Num()) { Out.Faults.Add(TEXT("some timed node never runs the clock")); }
	Out.Nodes = Visited.Num();
	Out.Edges = Used.Num();
	Out.Lines = HeardLines.Num();
	Out.States = Seen.Num();
	Out.Expiries = Deadlines.Num();
	Out.Endings = Endings.Num();
	return Out;
}
