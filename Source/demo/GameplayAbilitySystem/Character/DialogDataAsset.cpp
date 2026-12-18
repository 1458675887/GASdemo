#include "DialogDataAsset.h"
#include "../../Story/PlayerStorySubsystem.h"

#include "GameFramework/Actor.h"
#include "UObject/UnrealType.h"

namespace
{
	template<class Property, class Getter>
	bool writeColumn(AActor& manager, FName name, const TArray<FDemoDialogNode>& nodes, Getter getValue)
	{
		FArrayProperty* column = FindFProperty<FArrayProperty>(manager.GetClass(), name);
		Property* inner = column ? CastField<Property>(column->Inner) : nullptr;
		if (!inner)
		{
			UE_LOG(LogTemp, Error, TEXT("Invalid AstroDialog column %s"), *name.ToString());
			return false;
		}

		FScriptArrayHelper values(column, column->ContainerPtrToValuePtr<void>(&manager));
		values.Resize(nodes.Num());
		for (int32 i = 0; i < nodes.Num(); ++i)
		{
			inner->SetPropertyValue(values.GetRawPtr(i), Invoke(getValue, nodes[i]));
		}
		return true;
	}
}

const UDialogDataAsset* UDialogDataAsset::selectEntry(const UPlayerStorySubsystem& story) const
{
	const FDialogEntryRule* best = nullptr;
	for (const auto& rule : entryRules)
	{
		if (rule.dialogue && (!best || rule.priority > best->priority) && story.matches(rule.requiredTags, rule.blockedTags))
			best = &rule;
	}
	return best ? best->dialogue.Get() : this;
}

bool UDialogDataAsset::applyTo(AActor& manager, const UPlayerStorySubsystem& story, TArray<FDemoDialogNode>& session) const
{
	session = nodes;
	for (auto& node : session)
	{
		node.choices.RemoveAll([&story](const FDemoDialogChoice& choice)
		{
			return !story.matches(choice.requiredTags, choice.blockedTags);
		});
	}
	const auto validTarget = [&session](int32 id) { return id == INDEX_NONE || session.IsValidIndex(id); };
	if (session.IsEmpty())
	{
		return false;
	}
	for (int32 i = 0; i < session.Num(); ++i)
	{
		const FDemoDialogNode& node = session[i];
		if (!validTarget(node.nextId) || node.choices.Num() > 3 ||
			node.choices.ContainsByPredicate([&](const FDemoDialogChoice& choice) { return !validTarget(choice.target); }))
		{
			UE_LOG(LogTemp, Error, TEXT("Invalid dialog target or choice count in %s node %d"), *GetName(), i);
			return false;
		}
	}

	// SelectChoice calls ShowNode directly, unlike Advance which handles -1.
	// Supply a valid transient row for exit choices, never an invalid array index.
	const int32 exitIndex = session.Num();
	bool needsExit = false;
	for (auto& node : session)
	{
		for (auto& choice : node.choices)
		{
			if (choice.target == INDEX_NONE)
			{
				choice.target = exitIndex;
				needsExit = true;
			}
		}
	}
	if (needsExit)
		session.AddDefaulted();

	if (!writeColumn<FStrProperty>(manager, TEXT("NodeSpeakers"), session, &FDemoDialogNode::speaker) ||
		!writeColumn<FStrProperty>(manager, TEXT("NodeContents"), session, &FDemoDialogNode::content) ||
		!writeColumn<FBoolProperty>(manager, TEXT("NodeIsLeft"), session, &FDemoDialogNode::isLeft) ||
		!writeColumn<FIntProperty>(manager, TEXT("NodeNextIds"), session, &FDemoDialogNode::nextId) ||
		!writeColumn<FIntProperty>(manager, TEXT("NodeChoiceCounts"), session, [](const auto& node) { return node.choices.Num(); }))
	{
		return false;
	}

	for (int32 i = 0; i < 3; ++i)
	{
		const FName textName(*FString::Printf(TEXT("NodeChoice%c"), 'A' + i));
		const FName targetName(*FString::Printf(TEXT("NodeTarget%c"), 'A' + i));
		if (!writeColumn<FStrProperty>(manager, textName, session, [i](const auto& node)
			{ return node.choices.IsValidIndex(i) ? node.choices[i].text : FString(); }) ||
			!writeColumn<FIntProperty>(manager, targetName, session, [i](const auto& node)
			{ return node.choices.IsValidIndex(i) ? node.choices[i].target : INDEX_NONE; }))
		{
			return false;
		}
	}
	if (needsExit)
		session.Pop();
	return true;
}
