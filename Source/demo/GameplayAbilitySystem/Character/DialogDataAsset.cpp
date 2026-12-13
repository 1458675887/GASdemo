#include "DialogDataAsset.h"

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

bool UDialogDataAsset::applyTo(AActor& manager) const
{
	const auto validTarget = [this](int32 id) { return id == INDEX_NONE || nodes.IsValidIndex(id); };
	if (nodes.IsEmpty())
	{
		return false;
	}
	for (int32 i = 0; i < nodes.Num(); ++i)
	{
		const FDemoDialogNode& node = nodes[i];
		if (!validTarget(node.nextId) || node.choices.Num() > 3 ||
			node.choices.ContainsByPredicate([&](const FDemoDialogChoice& choice) { return !validTarget(choice.target); }))
		{
			UE_LOG(LogTemp, Error, TEXT("Invalid dialog target or choice count in %s node %d"), *GetName(), i);
			return false;
		}
	}

	if (!writeColumn<FStrProperty>(manager, TEXT("NodeSpeakers"), nodes, &FDemoDialogNode::speaker) ||
		!writeColumn<FStrProperty>(manager, TEXT("NodeContents"), nodes, &FDemoDialogNode::content) ||
		!writeColumn<FBoolProperty>(manager, TEXT("NodeIsLeft"), nodes, &FDemoDialogNode::isLeft) ||
		!writeColumn<FIntProperty>(manager, TEXT("NodeNextIds"), nodes, &FDemoDialogNode::nextId) ||
		!writeColumn<FIntProperty>(manager, TEXT("NodeChoiceCounts"), nodes, [](const auto& node) { return node.choices.Num(); }))
	{
		return false;
	}

	for (int32 i = 0; i < 3; ++i)
	{
		const FName textName(*FString::Printf(TEXT("NodeChoice%c"), 'A' + i));
		const FName targetName(*FString::Printf(TEXT("NodeTarget%c"), 'A' + i));
		if (!writeColumn<FStrProperty>(manager, textName, nodes, [i](const auto& node)
			{ return node.choices.IsValidIndex(i) ? node.choices[i].text : FString(); }) ||
			!writeColumn<FIntProperty>(manager, targetName, nodes, [i](const auto& node)
			{ return node.choices.IsValidIndex(i) ? node.choices[i].target : INDEX_NONE; }))
		{
			return false;
		}
	}
	return true;
}
