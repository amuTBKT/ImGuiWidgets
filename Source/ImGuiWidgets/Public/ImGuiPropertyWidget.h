// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/ScopeExit.h"
#include "UObject/Object.h"
#include "UObject/UnrealType.h"
#include "Containers/AnsiString.h"

struct FSlateColor;
struct FImGuiTickContext;
struct FImGuiPropertyWidget;

namespace FImGui
{
	constexpr float PropertyWidget_DefaultRowHeight = 27.f;
	constexpr float PropertyWidget_AssetPropertyRowHeight = 64.f;

	FORCEINLINE bool IsStaticArrayProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->ArrayDim != 1;
	}
	FORCEINLINE bool IsArrayProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA(FArrayProperty::StaticClass());
	}
	FORCEINLINE bool IsSetProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA(FSetProperty::StaticClass());
	}
	FORCEINLINE bool IsMapProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA(FMapProperty::StaticClass());
	}
	FORCEINLINE bool IsStructProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA(FStructProperty::StaticClass());
	}
	FORCEINLINE bool IsSoftObjectPathProperty(const FProperty* Property)
	{
		const FStructProperty* StructProp = CastField<const FStructProperty>(Property);
		return StructProp && StructProp->Struct == TBaseStructure<FSoftObjectPath>::Get();
	}
	FORCEINLINE bool IsSoftClassPathProperty(const FProperty* Property)
	{
		const FStructProperty* StructProp = CastField<const FStructProperty>(Property);
		return StructProp && StructProp->Struct == TBaseStructure<FSoftClassPath>::Get();
	}
	FORCEINLINE bool IsEditInlineProperty(TNonNullPtr<const FProperty> Property)
	{
#if WITH_METADATA
		const FMapProperty* OwnerMapProperty = Property->GetOwner<FMapProperty>();
		if (OwnerMapProperty && OwnerMapProperty->KeyProp == Property)
		{
			return false;
		}

		static const FName EditInlineMeta("EditInline");
		if (Property->HasMetaData(EditInlineMeta))
		{
			return true;
		}

		// TODO: maybe need to check if owner is a container here?
		const FProperty* OwnerProperty = Property->GetOwner<FProperty>();
		return OwnerProperty ? OwnerProperty->HasMetaData(EditInlineMeta) : false;
#else
		return false;
#endif
	}
	FORCEINLINE bool IsAssetProperty(TNonNullPtr<const FProperty> Property)
	{
#if WITH_METADATA
		if (IsEditInlineProperty(Property))
		{
			return false;
		}
#endif

		if (Property->IsA(FClassProperty::StaticClass()) || Property->IsA(FSoftClassProperty::StaticClass()))
		{
			return false;
		}

		return	Property->IsA(FObjectProperty::StaticClass())	  ||
				Property->IsA(FSoftObjectProperty::StaticClass()) ||
				Property->IsA(FWeakObjectProperty::StaticClass()) ||
				IsSoftObjectPathProperty(Property);
	}
	IMGUIWIDGETS_API const void* GetPropertyDefaultValue(TNonNullPtr<const FProperty> Property);
	FORCEINLINE bool IsPropertyIdentical(TNonNullPtr<const FProperty> Property, void* PropertyContainer, const void* PropertyContainer_CDO, int32 ArrayIndex)
	{
		if (PropertyContainer && PropertyContainer_CDO)
		{
			return Property->Identical_InContainer(PropertyContainer, PropertyContainer_CDO, FMath::Max(0, ArrayIndex));
		}
		else if (PropertyContainer == nullptr && PropertyContainer_CDO == nullptr)
		{
			return true;
		}
		return false;
	}
	FORCEINLINE bool CanSetPropertyValue(TNonNullPtr<const FProperty> Property, const void* NewValue, const void* OwnerPropertyContainer)
	{
		if (!OwnerPropertyContainer)
		{
			return true;
		}

		const FSetProperty* OwnerSetProperty = Property->GetOwner<FSetProperty>();
		const FMapProperty* OwnerMapProperty = Property->GetOwner<FMapProperty>();
		if (OwnerSetProperty || OwnerMapProperty)
		{
			if (OwnerSetProperty)
			{
				FScriptSetHelper SetHelper(OwnerSetProperty, OwnerPropertyContainer);
				if (SetHelper.FindElementIndex(NewValue) != INDEX_NONE)
				{
					return false;
				}
			}
			if (OwnerMapProperty && Property == OwnerMapProperty->KeyProp)
			{
				FScriptMapHelper MapHelper(OwnerMapProperty, OwnerPropertyContainer);
				if (MapHelper.FindMapIndexWithKey(NewValue) != INDEX_NONE)
				{
					return false;
				}
			}
		}
		return true;
	}
	FORCEINLINE bool CanResetProperty(TNonNullPtr<const FProperty> Property, const void* PropertyContainer, const void* PropertyContainer_CDO, const void* OwnerPropertyContainer, int32 ArrayIndex)
	{
		// check for hash collisions if property belongs to a container
		if (OwnerPropertyContainer)
		{
			const FSetProperty* OwnerSetProperty = Property->GetOwner<FSetProperty>();
			const FMapProperty* OwnerMapProperty = Property->GetOwner<FMapProperty>();
			if (OwnerSetProperty || OwnerMapProperty)
			{
				void* NewElementPtr = FMemory_Alloca_Aligned(Property->GetSize(), Property->GetMinAlignment());
				Property->InitializeValue(NewElementPtr);
				ON_SCOPE_EXIT{ Property->DestroyValue(NewElementPtr); };

				if (PropertyContainer_CDO)
				{
					Property->CopyCompleteValue_InContainer(NewElementPtr, PropertyContainer_CDO);
				}
				else
				{
					Property->ClearValue_InContainer(NewElementPtr, 0);
				}

				if (OwnerSetProperty)
				{
					FScriptSetHelper SetHelper(OwnerSetProperty, OwnerPropertyContainer);
					if (SetHelper.FindElementIndex(NewElementPtr) != INDEX_NONE)
					{
						return false;
					}
				}
				if (OwnerMapProperty && Property == OwnerMapProperty->KeyProp)
				{
					FScriptMapHelper MapHelper(OwnerMapProperty, OwnerPropertyContainer);
					if (MapHelper.FindMapIndexWithKey(NewElementPtr) != INDEX_NONE)
					{
						if (Property->Identical_InContainer(PropertyContainer, NewElementPtr, FMath::Max(0, ArrayIndex)))
						{
							// already the same value, return true so that value property can be reset
							return true;
						}
						return false;
					}
				}
			}
		}
		return true;
	}
	FORCEINLINE void ResetProperty(TNonNullPtr<const FProperty> Property, void* PropertyContainer, const void* PropertyContainer_CDO, int32 ArrayIndex)
	{
		if (PropertyContainer_CDO)
		{
			if (IsStaticArrayProperty(Property) && ArrayIndex != INDEX_NONE)
				Property->CopySingleValue(Property->ContainerPtrToValuePtr<void>(PropertyContainer, ArrayIndex), Property->ContainerPtrToValuePtr<void>(PropertyContainer_CDO, ArrayIndex));
			else
				Property->CopyCompleteValue_InContainer(PropertyContainer, PropertyContainer_CDO);
		}
		else
		{
			Property->ClearValue_InContainer(PropertyContainer, FMath::Max(0, ArrayIndex));
		}
	}
	IMGUIWIDGETS_API float PropertyWidget_GetDesiredRowHeight(TNonNullPtr<const FProperty> Property);

	IMGUIWIDGETS_API bool DoesPropertySupportComboWidget(const FProperty* Property);
	IMGUIWIDGETS_API bool PropertyComboWidget(FImGuiTickContext* Context, UObject* Object, const FProperty* Property, void* PropertyContainer, int32 ArrayIndex = 0);
}

struct FImGuiPropertyDrawContext
{
	FImGuiTickContext* TickContext = nullptr;
	FImGuiPropertyWidget* Widget = nullptr;

	// outer UObject
	UObject* Object = nullptr;
	const UObject* Object_CDO = nullptr;

	const FProperty* Property = nullptr;

	// containers used to access property value
	void* PropertyContainer = nullptr;
	const void* PropertyContainer_CDO = nullptr;

	// container used to inspect owning property
	void* OwnerPropertyContainer = nullptr;

	// ui layout
	int32 IndentLevel = 0;
	float RowHeight = FImGui::PropertyWidget_DefaultRowHeight;

	FORCEINLINE void SetInnerProperty(const FProperty* InProperty, void* InContainer, const void* InContainer_CDO, void* InOwnerContainer)
	{
		IndentLevel += 1;
		Property = InProperty;
		PropertyContainer = InContainer;
		PropertyContainer_CDO = InContainer_CDO;
		OwnerPropertyContainer = InOwnerContainer;

		RowHeight = FImGui::PropertyWidget_GetDesiredRowHeight(InProperty);
	}
};
static_assert(TIsTrivial<FImGuiPropertyDrawContext>::Value);

struct FImGuiPropertyTypeCustomization
{
	float (*GetDesiredRowHeight)(TNonNullPtr<const FProperty> Property) = nullptr;
	bool  (*CustomHeaderContentFunc)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool bSkipDrawingWidget) = nullptr;
	void  (*CustomValueContentFunc)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex) = nullptr;
	void  (*CustomRowFunc)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex) = nullptr;
};

namespace FImGui
{
	IMGUIWIDGETS_API void PropertyWidget_RegisterCustomPropertyTypeLayout(FName PropertyTypeName, FImGuiPropertyTypeCustomization Customization);
	IMGUIWIDGETS_API void PropertyWidget_UnregisterCustomPropertyTypeLayout(FName PropertyTypeName);

	IMGUIWIDGETS_API void PropertyWidget_DrawRowIndent(const FImGuiPropertyDrawContext& Context);
	IMGUIWIDGETS_API bool PropertyWidget_DrawResetIcon(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API bool PropertyWidget_DrawContainerContextMenuWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API bool PropertyWidget_DrawPropertyWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API bool PropertyWidget_BeginPropertyHeaderRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API void PropertyWidget_BeginPropertyWidgetRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);

	IMGUIWIDGETS_API bool PropertyWidget_DrawCollapsingHeaderRow(const FImGuiPropertyDrawContext& Context, const char* Label, const FSlateColor& RowColor, const FSlateColor& RowColorHovered, uint32 TextColor = 0xFFFFFFFF);
	IMGUIWIDGETS_API void PropertyWidget_DrawRow(FImGuiPropertyDrawContext Context, int32 ArrayIndex);
	IMGUIWIDGETS_API bool PropertyWidget_DrawPropertyHeaderRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API void PropertyWidget_DrawPropertyWidgetRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex = INDEX_NONE);
}

struct FImGuiPropertyWidget
{
	IMGUIWIDGETS_API static FImGuiPropertyWidget MakeWidget();
	IMGUIWIDGETS_API void SetObject(UObject* Object);
	IMGUIWIDGETS_API bool Draw(FImGuiTickContext* Context, const char* Label);

	struct FPropertyCategory
	{
		FAnsiString Name;
		TArray<const FProperty*> Properties;

		int32 AdvancedPropertyStartIndex = INDEX_NONE;

		bool operator==(const FAnsiString& InName) const { return InName == Name; }
	};
	TArray<FPropertyCategory> Categories;

	TWeakObjectPtr<UObject> ObjectPtr;
};
