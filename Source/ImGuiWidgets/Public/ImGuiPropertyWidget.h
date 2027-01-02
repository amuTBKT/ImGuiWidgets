// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Misc/ScopeExit.h"
#include "UObject/Object.h"
#include "UObject/UnrealType.h"
#include "Containers/AnsiString.h"
#include "UObject/PropertyOptional.h"

struct FSlateColor;
struct FImGuiTickContext;
struct FImGuiPropertyWidget;

namespace ImGuiPropertyUtils
{
	FORCEINLINE bool IsPropertyEditable(TNonNullPtr<const FProperty> Property)
	{
		// TODO: handle EditCondition + EditCondtionHides meta
		return !Property->HasAnyPropertyFlags(CPF_EditConst);
	}
	FORCEINLINE bool IsStaticArrayProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->ArrayDim != 1;
	}
	FORCEINLINE bool IsArrayProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA<FArrayProperty>();
	}
	FORCEINLINE bool IsSetProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA<FSetProperty>();
	}
	FORCEINLINE bool IsMapProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA<FMapProperty>();
	}
	FORCEINLINE bool IsOptionalProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA<FOptionalProperty>();
	}
	FORCEINLINE bool IsStructProperty(TNonNullPtr<const FProperty> Property)
	{
		return Property->IsA<FStructProperty>();
	}
	FORCEINLINE bool IsSoftObjectPathProperty(TNonNullPtr<const FProperty> Property)
	{
		const FStructProperty* StructProp = CastField<const FStructProperty>(Property);
		return StructProp && StructProp->Struct == TBaseStructure<FSoftObjectPath>::Get();
	}
	FORCEINLINE bool IsSoftClassPathProperty(TNonNullPtr<const FProperty> Property)
	{
		const FStructProperty* StructProp = CastField<const FStructProperty>(Property);
		return StructProp && StructProp->Struct == TBaseStructure<FSoftClassPath>::Get();
	}
	FORCEINLINE bool IsInstancedProperty(TNonNullPtr<const FProperty> Property)
	{
#if 0 // deprecated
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
		// TODO: we don't want to show inline UObject widget for map's KeyProperty
		// probably not correct to treat it as non instanced though (can they be instanced??)
		// this function is only used to make UI decisions atm so fine for now...
		const FMapProperty* OwnerMapProperty = Property->GetOwner<FMapProperty>();
		if (OwnerMapProperty && OwnerMapProperty->KeyProp == Property)
		{
			return false;
		}

		if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			Property = ArrayProperty->Inner;
		}
		else if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
		{
			Property = SetProperty->ElementProp;
		}
		else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			Property = MapProperty->ValueProp;
		}
		else if (const FOptionalProperty* OptionalProperty = CastField<FOptionalProperty>(Property))
		{
			Property = OptionalProperty->GetValueProperty();
		}
		return Property->HasAnyPropertyFlags(CPF_InstancedReference | CPF_PersistentInstance);
#endif
	}
	FORCEINLINE bool IsAssetProperty(TNonNullPtr<const FProperty> Property)
	{
#if WITH_METADATA
		if (IsInstancedProperty(Property))
		{
			return false;
		}
#endif

		if (Property->IsA<FClassProperty>() || Property->IsA<FSoftClassProperty>())
		{
			return false;
		}

		return	Property->IsA<FObjectProperty>()	 ||
				Property->IsA<FSoftObjectProperty>() ||
				Property->IsA<FWeakObjectProperty>() ||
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
	FORCEINLINE void ResetProperty(TNonNullPtr<UObject> Object, TNonNullPtr<const FProperty> Property, void* PropertyContainer, const void* PropertyContainer_CDO, int32 ArrayIndex)
	{
		if (PropertyContainer_CDO)
		{
			if (IsStaticArrayProperty(Property))
			{
				if (ArrayIndex != INDEX_NONE)
				{
					void* DestValuePtr = Property->ContainerPtrToValuePtr<void>(PropertyContainer, ArrayIndex);
					const void* SrcValuePtr = Property->ContainerPtrToValuePtr<void>(PropertyContainer_CDO, ArrayIndex);

					FString ExportedText;
					Property->ExportText_Direct(ExportedText, SrcValuePtr, SrcValuePtr, nullptr, PPF_Copy);
					Property->ImportText_Direct(*ExportedText, DestValuePtr, Object, PPF_InstanceSubobjects);
				}
				else
				{
					for (int32 Index = 0; Index < Property->ArrayDim; ++Index)
					{
						void* DestValuePtr = Property->ContainerPtrToValuePtr<void>(PropertyContainer, Index);
						const void* SrcValuePtr = Property->ContainerPtrToValuePtr<void>(PropertyContainer_CDO, Index);

						FString ExportedText;
						Property->ExportText_Direct(ExportedText, SrcValuePtr, SrcValuePtr, nullptr, PPF_Copy);
						Property->ImportText_Direct(*ExportedText, DestValuePtr, Object, PPF_InstanceSubobjects);
					}
				}
			}
			else
			{
				FString ExportedText;
				Property->ExportText_InContainer(0, ExportedText, PropertyContainer_CDO, PropertyContainer_CDO, nullptr, PPF_Copy);
				Property->ImportText_InContainer(*ExportedText, PropertyContainer, Object, PPF_InstanceSubobjects);
			}
		}
		else
		{
			Property->ClearValue_InContainer(PropertyContainer, FMath::Max(0, ArrayIndex));
		}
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
	IMGUIWIDGETS_API bool TrySetPropertyValue(TNonNullPtr<UObject> Object, TNonNullPtr<const FProperty> Property, void* PropertyContainer, int32 ArrayIndex, const void* Value, const void* OwnerPropertyContainer);
}

namespace ImGuiPropertyWidget
{
	constexpr float DefaultRowHeight = 27.f;
	constexpr float AssetPropertyRowHeight = 64.f;

	static constexpr float ContainerContextMenuButtonWidth = 36.f;
	static constexpr float ContainerContextMenuButtonWidth_Optional = 28.f;

	IMGUIWIDGETS_API float GetDesiredRowHeight(TNonNullPtr<const FProperty> Property);

	// width for context menu button showed for container elements (for Insert/Delete/Duplicate options)
	FORCEINLINE float GetContainerContextMenuButtonWidth(TNonNullPtr<const FProperty> Property)
	{
		using namespace ImGuiPropertyUtils;

		const FProperty* OwnerProperty = Property->GetOwner<FProperty>();
		if (!OwnerProperty)
		{
			return 0.f;
		}

		if (IsOptionalProperty(OwnerProperty))
		{
			return ContainerContextMenuButtonWidth_Optional;
		}

		if (IsArrayProperty(OwnerProperty) || IsSetProperty(OwnerProperty) || IsMapProperty(OwnerProperty))
		{
			return ContainerContextMenuButtonWidth;
		}

		return 0.f;
	}
};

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
	float RowHeight = ImGuiPropertyWidget::DefaultRowHeight;

	FORCEINLINE void SetInnerProperty(const FProperty* InProperty, void* InContainer, const void* InContainer_CDO, void* InOwnerContainer)
	{
		IndentLevel += 1;
		Property = InProperty;
		PropertyContainer = InContainer;
		PropertyContainer_CDO = InContainer_CDO;
		OwnerPropertyContainer = InOwnerContainer;

		RowHeight = ImGuiPropertyWidget::GetDesiredRowHeight(InProperty);
	}
};
static_assert(TIsTrivial<FImGuiPropertyDrawContext>::Value);

struct FImGuiPropertyTypeCustomization
{
	float (*GetDesiredRowHeight)(TNonNullPtr<const FProperty> Property) = nullptr;
	bool  (*CustomHeaderContentFunc)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool bSkipDrawingWidget) = nullptr;
	void  (*CustomValueContentFunc)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float AvailableContentWidth) = nullptr;
	void  (*CustomRowFunc)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex) = nullptr;

	TArrayView<const FProperty*> (*GetSortedChildProperties)(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex) = nullptr;
};

namespace ImGuiPropertyWidget
{
	IMGUIWIDGETS_API void  RegisterCustomPropertyTypeLayout(FName PropertyTypeName, FImGuiPropertyTypeCustomization Customization);
	IMGUIWIDGETS_API void  UnregisterCustomPropertyTypeLayout(FName PropertyTypeName);

	FORCEINLINE bool TrySetPropertyValue(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, const void* Value)
	{
		return ImGuiPropertyUtils::TrySetPropertyValue(Context.Object, Context.Property, Context.PropertyContainer, ArrayIndex, Value, Context.OwnerPropertyContainer);
	}

	template <typename TPropertyType, typename TValueType>
	FORCEINLINE bool TrySetPropertyValue(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, const TPropertyType* TypedProperty, const TValueType& Value)
	{
		check(TypedProperty);
		static_assert(std::is_same_v<typename TPropertyType::TCppType, TValueType>);
		return ImGuiPropertyUtils::TrySetPropertyValue(Context.Object, TypedProperty, Context.PropertyContainer, ArrayIndex, &Value, Context.OwnerPropertyContainer);
	}

	FORCEINLINE const char* GetDefaultPropertyLabel(TNonNullPtr<const FProperty> Property, int32 ArrayIndex)
	{
		static char LabelBuffer[128] = { 0 };
		if (ArrayIndex == INDEX_NONE)
		{
			FCStringAnsi::Snprintf(LabelBuffer, sizeof(LabelBuffer), "%s", TCHAR_TO_UTF8(*Property->GetName()));
		}
		else if (const FMapProperty* OwnerMapProperty = Property->GetOwner<FMapProperty>())
		{
			const bool bIsMapKeyProperty = OwnerMapProperty->KeyProp == Property;
			FCStringAnsi::Snprintf(LabelBuffer, sizeof(LabelBuffer), "%s (%s)", bIsMapKeyProperty ? "Key" : "Value", TCHAR_TO_UTF8(*Property->GetCPPType()));
		}
		else
		{
			FCStringAnsi::Snprintf(LabelBuffer, sizeof(LabelBuffer), "Index [ %i ]", ArrayIndex);
		}
		return LabelBuffer;
	}

	IMGUIWIDGETS_API bool  BeginPropertyHeaderRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API void  BeginPropertyWidgetRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API void  DrawRowIndent(const FImGuiPropertyDrawContext& Context);
	IMGUIWIDGETS_API bool  DrawPropertyWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float ContentRegionAvailWidth = -1.f);
	IMGUIWIDGETS_API bool  DrawContainerContextMenuWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API bool  DrawResetIcon(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);

	IMGUIWIDGETS_API bool  DrawCollapsingHeaderRow(const FImGuiPropertyDrawContext& Context, const char* Label, const FSlateColor& RowColor, const FSlateColor& RowColorHovered, uint32 TextColor = 0xFFFFFFFF);
	IMGUIWIDGETS_API void  DrawRow(FImGuiPropertyDrawContext Context, int32 ArrayIndex);
	IMGUIWIDGETS_API bool  DrawPropertyHeaderRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex);
	IMGUIWIDGETS_API void  DrawPropertyWidgetRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex = INDEX_NONE);

	FORCEINLINE static void DrawStructPropertyInner(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);
		void* StructContainer = StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
		const void* StructContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
		for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
		{
			FImGuiPropertyDrawContext MemberPropContext = Context;
			MemberPropContext.SetInnerProperty(*It, StructContainer, StructContainer_CDO, Context.PropertyContainer);
			DrawRow(MoveTemp(MemberPropContext), INDEX_NONE);
		}
	}
	FORCEINLINE static void DrawStructPropertyInner(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, TArrayView<const FProperty*> ChildProperties)
	{
		const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);
		void* StructContainer = StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
		const void* StructContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
		for (const FProperty* ChildProperty : ChildProperties)
		{
			FImGuiPropertyDrawContext MemberPropContext = Context;
			MemberPropContext.SetInnerProperty(ChildProperty, StructContainer, StructContainer_CDO, Context.PropertyContainer);
			DrawRow(MoveTemp(MemberPropContext), INDEX_NONE);
		}
	}

	FORCEINLINE static void DrawObjectPropertyInner(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		const FObjectPropertyBase* ObjectProperty = CastFieldChecked<FObjectPropertyBase>(Context.Property);
		UObject* Object = ObjectProperty->GetObjectPropertyValue_InContainer(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(ObjectProperty) ? ArrayIndex : 0);
		if (!ensure(Object))
		{
			return;
		}

		const UClass* Class = Object->GetClass();

		const UObject* Object_CDO = !Context.PropertyContainer_CDO ? nullptr : ObjectProperty->GetObjectPropertyValue_InContainer(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(ObjectProperty) ? ArrayIndex : 0);
		if (!Object_CDO || Object_CDO->GetClass() != Class)
		{
			Object_CDO = Class->GetDefaultObject();
		}

		for (TFieldIterator<FProperty> It(Class); It; ++It)
		{
			FImGuiPropertyDrawContext MemberPropContext = Context;
			MemberPropContext.SetInnerProperty(*It, Object, Object_CDO, nullptr);
			DrawRow(MoveTemp(MemberPropContext), INDEX_NONE);
		}
	}
	FORCEINLINE static void DrawObjectPropertyInner(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, TArrayView<const FProperty*> ChildProperties)
	{
		const FObjectPropertyBase* ObjectProperty = CastFieldChecked<FObjectPropertyBase>(Context.Property);
		UObject* Object = ObjectProperty->GetObjectPropertyValue_InContainer(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(ObjectProperty) ? ArrayIndex : 0);
		if (!ensure(Object))
		{
			return;
		}

		const UClass* Class = Object->GetClass();

		const UObject* Object_CDO = !Context.PropertyContainer_CDO ? nullptr : ObjectProperty->GetObjectPropertyValue_InContainer(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(ObjectProperty) ? ArrayIndex : 0);
		if (!Object_CDO || Object_CDO->GetClass() != Class)
		{
			Object_CDO = Class->GetDefaultObject();
		}

		for (const FProperty* ChildProperty : ChildProperties)
		{
			FImGuiPropertyDrawContext MemberPropContext = Context;
			MemberPropContext.SetInnerProperty(ChildProperty, Object, Object_CDO, nullptr);
			DrawRow(MoveTemp(MemberPropContext), INDEX_NONE);
		}
	}
}

struct FImGuiPropertyWidget
{
	IMGUIWIDGETS_API static FImGuiPropertyWidget MakeWidget();
	IMGUIWIDGETS_API void SetObject(UObject* Object);
	IMGUIWIDGETS_API bool Draw(FImGuiTickContext* Context, const char* Label);

	struct FScratchDataKey
	{
		const FProperty* Property = nullptr;
		const void* PropertyContainer = nullptr;
		int32 ArrayIndex = 0;

		friend bool operator==(const FScratchDataKey& LHS, const FScratchDataKey& RHS)
		{
			return LHS.Property == RHS.Property && LHS.PropertyContainer == RHS.PropertyContainer && LHS.ArrayIndex == RHS.ArrayIndex;
		}

		friend uint32 GetTypeHash(const FScratchDataKey& Key)
		{
			return HashCombine(HashCombine(GetTypeHash(Key.Property), GetTypeHash(Key.PropertyContainer)), GetTypeHash(Key.ArrayIndex));
		}
	};

	struct FScratchData
	{
		void* Ptr = nullptr;
		void (*CleanupFunc)(void*) = nullptr;
		uint8 InlineStorage[64];

		void Release()
		{
			if (CleanupFunc)
			{
				CleanupFunc(Ptr);
			}
			if (IsHeapAllocated())
			{
				FMemory::Free(Ptr);
			}
		}

		bool IsHeapAllocated() const
		{
			if (Ptr >= std::begin(InlineStorage) && Ptr < std::end(InlineStorage))
			{
				return false;
			}
			return true;
		}
	};

	template <typename T>
	FORCEINLINE T* GetScratchData(FScratchDataKey Key)
	{
		auto* ExistingData = WidgetScratchData.Find(Key);
		if (ExistingData)
		{
			return (T*)ExistingData->Ptr;
		}
		return nullptr;
	}

	template <typename T>
	FORCEINLINE T* AllocateScratchData(FScratchDataKey Key, const T& Value = {})
	{
		static_assert(TIsTrivial<T>::Value);
		return AllocateScratchData<T>(Key, Value, nullptr);
	}

	template <typename T>
	FORCEINLINE T* AllocateScratchData(FScratchDataKey Key, const T& Value, void (*ReleaseFunc)(void*))
	{
		check(TIsTrivial<FImGuiPropertyDrawContext>::Value || ReleaseFunc != nullptr);

		auto* ExistingData = WidgetScratchData.Find(Key);
		if (!ExistingData)
		{
			ExistingData = &WidgetScratchData.Add(Key, FScratchData{});
			uint8* RawPtr = ExistingData->InlineStorage;
			RawPtr = Align(RawPtr, alignof(T));
			if (RawPtr + sizeof(T) > std::end(ExistingData->InlineStorage))
			{
				RawPtr = (uint8*)FMemory::Malloc(sizeof(T), alignof(T));
			}
			ExistingData->Ptr = new(RawPtr) T(Value);
			ExistingData->CleanupFunc = ReleaseFunc;
		}

		return (T*)ExistingData->Ptr;
	}

	FORCEINLINE void ReleaseScratchData(FScratchDataKey Key)
	{
		WidgetScratchDataPendingDelete.AddUnique(Key);
	}

	FORCEINLINE void ClearScratchData()
	{
		for (auto& ScratchDataPair : WidgetScratchData)
		{
			ScratchDataPair.Value.Release();
		}
		WidgetScratchData.Reset();
	}

	struct FPropertyCategory
	{
		FAnsiString Name;
		TArray<const FProperty*> Properties;

		int32 AdvancedPropertyStartIndex = INDEX_NONE;

		bool operator==(const FAnsiString& InName) const { return InName == Name; }
	};
	TArray<FPropertyCategory> Categories;

	TWeakObjectPtr<UObject> ObjectPtr;

	TMap<FScratchDataKey, FScratchData> WidgetScratchData;
	TArray<FScratchDataKey> WidgetScratchDataPendingDelete;
};
