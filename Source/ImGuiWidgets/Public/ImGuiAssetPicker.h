// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ImGuiWidgets.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/SoftObjectPtr.h"

enum class EImGuiAssetPickerFlags
{
	None			= 0,
	DisablePreview	= 1 << 0,	// Draw compact widget without asset thumbnail
	ShowListOnly	= 1 << 1,	// Draw only asset list box, can be used with ImGui::BeginMenu
	ShowResetIcon	= 1 << 2,	// Draw reset to default icon (handled externally when used with details view)
};
ENUM_CLASS_FLAGS(EImGuiAssetPickerFlags);

class FImGuiAssetPicker
{
public:
	using FFilter = TVariant<FImGuiAssetTagFilter, FImGuiAllowedClassFilter, FImGuiDisallowedClassFilter>;

	[[nodiscard]] IMGUIWIDGETS_API static FImGuiAssetPicker MakeWidget(const FSoftClassPath& ClassPath, TArray<FFilter> OptionalFilters = {});

	FORCEINLINE FImGuiAssetPicker& SetMaxRowsVisible(uint8 Count)
	{
		MaxRowsVisible = Count;
		return *this;
	}

	template <typename TImGuiFilterType>
	[[nodiscard]] FORCEINLINE FImGuiAssetPicker& AddFilter(TImGuiFilterType Filter)
	{
		OptionalFilters.Add(FFilter(TInPlaceType<TImGuiFilterType>(), MoveTemp(Filter)));
		return *this;
	}

	template <typename TImGuiFilterType>
	void DisableFilter(TImGuiFilterType Filter)
	{
		for (int32 FilterIndex = 0; FilterIndex < OptionalFilters.Num(); ++FilterIndex)
		{
			const TImGuiFilterType* ExistingFilter = OptionalFilters[FilterIndex].TryGet<TImGuiFilterType>();
			if (ExistingFilter && *ExistingFilter == Filter)
			{
				OptionalFilters.RemoveAt(FilterIndex);
				ContainerRevisionId = UINT32_MAX;
				break;
			}
		}
	}
	template <typename TImGuiFilterType>
	void EnableFilter(TImGuiFilterType Filter)
	{
		for (int32 FilterIndex = 0; FilterIndex < OptionalFilters.Num(); ++FilterIndex)
		{
			const TImGuiFilterType* ExistingFilter = OptionalFilters[FilterIndex].TryGet<TImGuiFilterType>();
			if (ExistingFilter && *ExistingFilter == Filter)
			{
				return;
			}
		}
		OptionalFilters.Add(FFilter(TInPlaceType<TImGuiFilterType>(), MoveTemp(Filter)));
		ContainerRevisionId = UINT32_MAX;
	}

	template <typename TAssetType>
	FORCEINLINE bool Draw(FImGuiTickContext* Context, const char* Label, TSoftObjectPtr<TAssetType>& InOutSelectedAssetPtr, EImGuiAssetPickerFlags Flags = EImGuiAssetPickerFlags::None)
	{
		const UClass* AssetClass = GetAssetClass();
		if (!AssetClass)
		{
			DrawInvalidWidget(Context, Label, "'AssetType' unset!", Flags);
			return false;
		}
		if (TAssetType::StaticClass() != AssetClass)
		{
			DrawInvalidWidget(Context, Label, "Draw() called with unsupported asset type!", Flags);
			return false;
		}

		FSoftObjectPtr SelectedAsset{ InOutSelectedAssetPtr.ToSoftObjectPath() };
		if (DrawInternal(Context, Label, SelectedAsset, Flags))
		{
			InOutSelectedAssetPtr = TSoftObjectPtr<TAssetType>{ SelectedAsset.ToSoftObjectPath() };
			return true;
		}
		return false;
	}

	template <typename TAssetType>
	FORCEINLINE bool Draw(FImGuiTickContext* Context, const char* Label, TAssetType*& InOutSelectedAssetPtr, EImGuiAssetPickerFlags Flags = EImGuiAssetPickerFlags::None)
	{
		const UClass* AssetClass = GetAssetClass();
		if (!AssetClass)
		{
			DrawInvalidWidget(Context, Label, "'AssetType' unset!", Flags);
			return false;
		}
		if (TAssetType::StaticClass() != AssetClass)
		{
			DrawInvalidWidget(Context, Label, "Draw() called with unsupported asset type!", Flags);
			return false;
		}

		FSoftObjectPtr SelectedAsset{ InOutSelectedAssetPtr };
		if (DrawInternal(Context, Label, SelectedAsset, Flags))
		{
			InOutSelectedAssetPtr = Cast<TAssetType>(SelectedAsset.LoadSynchronous());
			return true;
		}
		return false;
	}

	template <typename TAssetType>
	FORCEINLINE bool Draw(FImGuiTickContext* Context, const char* Label, TWeakObjectPtr<TAssetType>& InOutSelectedAssetPtr, EImGuiAssetPickerFlags Flags = EImGuiAssetPickerFlags::None)
	{
		TAssetType* SelectedAsset = InOutSelectedAssetPtr.Get();
		if (Draw(Context, Label, SelectedAsset, Flags))
		{
			InOutSelectedAssetPtr = SelectedAsset;
			return true;
		}
		return false;
	}

	template <typename TAssetType>
	FORCEINLINE bool Draw(FImGuiTickContext* Context, const char* Label, TObjectPtr<TAssetType>& InOutSelectedAssetPtr, EImGuiAssetPickerFlags Flags = EImGuiAssetPickerFlags::None)
	{
		TAssetType* SelectedAsset = InOutSelectedAssetPtr.Get();
		if (Draw(Context, Label, SelectedAsset, Flags))
		{
			InOutSelectedAssetPtr = SelectedAsset;
			return true;
		}
		return false;
	}

	// TODO: Temp function for property widget, there we cannot use templated type version so need a generic UObject overload
	// Need to refactor this a bit
	FORCEINLINE bool Draw(FImGuiTickContext* Context, const char* Label, UObject*& InOutSelectedAssetPtr, EImGuiAssetPickerFlags Flags = EImGuiAssetPickerFlags::None)
	{
		const UClass* AssetClass = GetAssetClass();
		if (!AssetClass)
		{
			DrawInvalidWidget(Context, Label, "'AssetType' unset!", Flags);
			return false;
		}

		FSoftObjectPtr SelectedAsset{ InOutSelectedAssetPtr };
		if (DrawInternal(Context, Label, SelectedAsset, Flags))
		{
			InOutSelectedAssetPtr = SelectedAsset.LoadSynchronous();
			return true;
		}
		return false;
	}

private:
	IMGUIWIDGETS_API void DrawInvalidWidget(FImGuiTickContext* Context, const char* Label, const char* ErrorMessage, EImGuiAssetPickerFlags Flags);
	IMGUIWIDGETS_API bool DrawInternal(FImGuiTickContext* Context, const char* Label, FSoftObjectPtr& InOutSelectedAsset, EImGuiAssetPickerFlags Flags);
	void FilterAvailableAssets();

	const UClass* GetAssetClass()
	{
		UClass* AssetClass = AssetClassPtr.Get();
		if (AssetClass)
		{
			return AssetClass;
		}

		// check `bIsAssetTypeValid` to avoid spamming load
		if (bIsAssetTypeValid)
		{
			AssetClassPtr = AssetClass = Cast<UClass>(AssetClassPath.TryLoad());
			if (!AssetClass)
			{
				bIsAssetTypeValid = false;
			}
		}
		return AssetClass;
	}

private:
	FSoftClassPath AssetClassPath;
	TWeakObjectPtr<UClass> AssetClassPtr;
	TArray<FFilter> OptionalFilters;

	FImGuiTextFilter TextFilter;

	TArray<int32> FilteredAssetIndices;
	uint32 PackedAssetPathFilter : 7 = 0;
	uint32 bIsAssetTypeValid	 : 1 = true;
	uint32 MaxRowsVisible		 : 8 = 8;
	uint32 ContainerRevisionId = UINT32_MAX;
	int32 LastSelectedAssetIndex = INDEX_NONE;
	int32 LastSelectedAssetIndexInFilteredList = INDEX_NONE;
	FSoftObjectPtr LastSelectedAssetPtr;
};
