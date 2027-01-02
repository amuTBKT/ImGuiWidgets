// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#pragma once

#include "ImGuiPropertyWidget.h"
#include "ImGuiWidgets.h"
#include "ImGuiSubsystem.h"
#include "ImGuiAssetPicker.h"
#include "ImGuiClassPicker.h"

#include "PropertyPathHelpers.h"
#include "UObject/TextProperty.h"
#include "UObject/UObjectIterator.h"

#include "Framework/Application/SlateApplication.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Framework/Notifications/NotificationManager.h"

#if WITH_EDITOR
#include "Editor.h"
#include "ScopedTransaction.h"
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////////

namespace ImGuiPropertyWidgetUtils
{
	using namespace ImGuiPropertyUtils;

	struct FPropertyScope
	{
		FPropertyScope(TNonNullPtr<const FProperty> InProperty, int32 ArrayIndex)
		{
			ImGui::PushID(GetTypeHash(InProperty.Get()));

			if (ArrayIndex == INDEX_NONE && !IsPropertyEditable(InProperty))
			{
				ImGui::BeginDisabled(true);
				bRevertDisabledState = true;
			}
		}

		~FPropertyScope()
		{
			if (bRevertDisabledState)
			{
				ImGui::EndDisabled();
			}

			ImGui::PopID();
		}

		bool bRevertDisabledState = false;
	};

	struct FPropertyEditScope
	{
		FPropertyEditScope(TNonNullPtr<UObject> InObject, TNonNullPtr<const FProperty> InProperty, EPropertyChangeType::Type ChangeType, bool bShouldTransact = true)
			: Object(InObject)
			, Property(const_cast<FProperty*>(InProperty.Get()))
		{
#if WITH_EDITOR
			if (bShouldTransact && GEditor && GEditor->CanTransact() && ensure(!GIsTransacting))
			{
				FText ChangeDescription;
				switch (ChangeType)
				{
					case EPropertyChangeType::ArrayAdd: ChangeDescription = NSLOCTEXT("UnrealEd", "AddChild", "Add Child"); break;
					case EPropertyChangeType::ArrayRemove: ChangeDescription = NSLOCTEXT("UnrealEd", "DeleteChild", "Delete Child"); break;
					case EPropertyChangeType::ArrayClear: ChangeDescription = NSLOCTEXT("UnrealEd", "ClearChildren", "Clear Children"); break;
					case EPropertyChangeType::ValueSet:
					{
						ChangeDescription = FText::Format(NSLOCTEXT("PropertyEditor", "EditPropertyTransaction", "Edit {0}"), FText::FromString(*Property->GetName()));
					}break;
					case EPropertyChangeType::Duplicate: ChangeDescription = NSLOCTEXT("UnrealEd", "DuplicateChild", "Duplicate Child"); break;
					case EPropertyChangeType::ArrayMove: ChangeDescription = NSLOCTEXT("UnrealEd", "MoveRow", "Move Row"); break;
					default: ChangeDescription = FText::FromString("Unspecified"); break;
				};

				TransactionId = GEditor->BeginTransaction(TEXT("ImGuiPropertyWidget"), ChangeDescription, InObject);
				ensureAlways(TransactionId != INDEX_NONE);
			}

			Object->PreEditChange(Property);
			Object->Modify();
#endif
		}

		~FPropertyEditScope()
		{
#if WITH_EDITOR
			FPropertyChangedEvent PropertyChangedEvent(Property, PropertyChangeType);
			Object->PostEditChangeProperty(PropertyChangedEvent);

			if (TransactionId != INDEX_NONE)
			{
				GEditor->EndTransaction();
			}
#endif
		}

		UObject* Object = nullptr;
		FProperty* Property = nullptr;
		EPropertyChangeType::Type PropertyChangeType = EPropertyChangeType::Unspecified;
		int32 TransactionId = INDEX_NONE;
	};

	void ShowError(const FText& ErrorText)
	{
		if (!FSlateApplication::IsInitialized())
		{
			return;
		}

		FNotificationInfo InvalidOperation(ErrorText);
		InvalidOperation.ExpireDuration = 3.0f;
		TSharedPtr<SNotificationItem> Notification = FSlateNotificationManager::Get().AddNotification(InvalidOperation);
		if (Notification)
		{
			Notification->SetCompletionState(SNotificationItem::CS_Fail);
		}
	}

	void ShowError_FailedReset_DuplicateEntry(bool bIsSetProperty)
	{
		if (bIsSetProperty)
		{
			ShowError(NSLOCTEXT("PropertyHandleImplementation", "DuplicateSetElement", "Duplicate elements are not allowed in Set properties."));
		}
		else
		{
			ShowError(NSLOCTEXT("PropertyHandleImplementation", "DuplicateMapKey", "Duplicate keys are not allowed in Map properties."));
		}
	}

	void ShowError_FailedInsert_DuplicateEntry(bool bIsSetProperty)
	{
		if (bIsSetProperty)
		{
			ShowError(NSLOCTEXT("PropertyHandleImplementation", "DuplicateSetElement_Add", "Cannot add a new element to the set while an element with the same value exists."));
		}
		else
		{
			ShowError(NSLOCTEXT("PropertyHandleImplementation", "DuplicateMapKey_Add", "Cannot add a new key to the map while a key with the same value exists."));
		}
	}

	void ShowError_FailedEdit_DuplicateEntry(bool bIsSetProperty)
	{
		if (bIsSetProperty)
		{
			ShowError(NSLOCTEXT("PropertyHandleImplementation", "DuplicateSetElement", "Duplicate elements are not allowed in Set properties."));
		}
		else
		{
			ShowError(NSLOCTEXT("PropertyHandleImplementation", "DuplicateMapKey", "Duplicate keys are not allowed in Map properties."));
		}
	}

	struct FPropertyOperation
	{
		enum class EOperationType
		{
			Move,
			Insert,
			Duplicate,
			Delete,
			Clear,
		};
		static FPropertyOperation MakeMoveOperation(UObject* Object, const FArrayProperty* Property, void* Container, int32 OldIndex, int32 NewIndex)
		{
			FPropertyOperation Result{};
			Result.OuterObject = Object;
			Result.Property = Property;
			Result.Container = Container;
			Result.OperationType = EOperationType::Move;
			Result.IndexA = OldIndex;
			Result.IndexB = NewIndex;
			return Result;
		}
		static FPropertyOperation MakeDuplicateOperation(UObject* Object, const FArrayProperty* Property, void* Container, int32 Index)
		{
			FPropertyOperation Result{};
			Result.OuterObject = Object;
			Result.Property = Property;
			Result.Container = Container;
			Result.IndexA = Index;
			Result.OperationType = EOperationType::Duplicate;
			return Result;
		}
		static FPropertyOperation MakeInsertOperation(UObject* Object, const FProperty* Property, void* Container, int32 Index)
		{
			FPropertyOperation Result{};
			Result.OuterObject = Object;
			Result.Property = Property;
			Result.Container = Container;
			Result.IndexA = Index;
			Result.OperationType = EOperationType::Insert;
			return Result;
		}
		static FPropertyOperation MakeDeleteOperation(UObject* Object, const FProperty* Property, void* Container, int32 Index)
		{
			FPropertyOperation Result{};
			Result.OuterObject = Object;
			Result.Property = Property;
			Result.Container = Container;
			Result.OperationType = EOperationType::Delete;
			Result.IndexA = Index;
			return Result;
		}
		static FPropertyOperation MakeClearOperation(UObject* Object, const FProperty* Property, void* Container)
		{
			FPropertyOperation Result{};
			Result.OuterObject = Object;
			Result.Property = Property;
			Result.Container = Container;
			Result.OperationType = EOperationType::Clear;
			return Result;
		}

		void Apply_Array(const FArrayProperty* ArrayProperty) const
		{
			FScriptArrayHelper ArrayHelper(ArrayProperty, Container);

			switch (OperationType)
			{
			case EOperationType::Move:
			{
				int32 OldIndex = IndexA;
				int32 NewIndex = IndexB;

				// when dragging to a greater index we push the element after the selected index
				if (NewIndex > OldIndex)
				{
					NewIndex += 1;
				}
				else
				{
					OldIndex += 1;
				}

				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayMove };

				ArrayHelper.InsertValues(NewIndex);

				// copy and remove old element
				ArrayProperty->Inner->CopySingleValue(ArrayHelper.GetElementPtr(NewIndex), ArrayHelper.GetElementPtr(OldIndex));
				ArrayHelper.RemoveValues(OldIndex);
			}break;
			case EOperationType::Insert:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayAdd }; // no EPropertyChangeType::ArrayInsert
				ArrayHelper.InsertValues(IndexA);
			}break;
			case EOperationType::Duplicate:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::Duplicate };

				ArrayHelper.InsertValues(IndexA);

				FString ExportedText;
				ArrayProperty->Inner->ExportText_InContainer(0, ExportedText, ArrayHelper.GetElementPtr(IndexA + 1), nullptr, nullptr, PPF_Copy | PPF_Delimited);
				ArrayProperty->Inner->ImportText_InContainer(*ExportedText, ArrayHelper.GetElementPtr(IndexA), OuterObject, PPF_Copy | PPF_Delimited | PPF_InstanceSubobjects);
			}break;
			case EOperationType::Delete:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayRemove };
				ArrayHelper.RemoveValues(IndexA);
			}break;
			case EOperationType::Clear:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayClear };
				ArrayHelper.EmptyValues();
			}break;
			default: checkNoEntry(); break;
			}
		}
		void Apply_Set(const FSetProperty* SetProperty) const
		{
			FScriptSetHelper SetHelper(SetProperty, Container);
			switch (OperationType)
			{
			case EOperationType::Insert:
			{
				const void* DefaultElementValue = GetPropertyDefaultValue(SetHelper.ElementProp);
				if (SetHelper.FindElementIndex(DefaultElementValue) != INDEX_NONE)
				{
					ShowError_FailedInsert_DuplicateEntry(true);
				}
				else
				{
					FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayAdd };
					SetHelper.AddElement(DefaultElementValue);
				}
			}break;
			case EOperationType::Clear:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayClear };
				SetHelper.EmptyElements();
			}break;
			case EOperationType::Delete:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayRemove };
				SetHelper.RemoveAt(IndexA);
			}break;
			default: checkNoEntry(); break;
			}
		}
		void Apply_Map(const FMapProperty* MapProperty) const
		{
			FScriptMapHelper MapHelper(MapProperty, Container);
			switch (OperationType)
			{
			case EOperationType::Insert:
			{
				const void* DefaultKeyValue = GetPropertyDefaultValue(MapHelper.KeyProp);
				if (MapHelper.FindMapIndexWithKey(DefaultKeyValue) != INDEX_NONE)
				{
					ShowError_FailedInsert_DuplicateEntry(false);
				}
				else
				{
					FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayAdd };
					MapHelper.AddPair(DefaultKeyValue, GetPropertyDefaultValue(MapProperty->ValueProp));
				}
			}break;
			case EOperationType::Clear:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayClear };
				MapHelper.EmptyValues();
			}break;
			case EOperationType::Delete:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ArrayRemove };
				MapHelper.RemoveAt(IndexA);
			}break;
			default: checkNoEntry(); break;
			}
		}
		void Apply_Optional(const FOptionalProperty* OptionalProperty) const
		{
			switch (OperationType)
			{
			case EOperationType::Insert:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ValueSet };
				OptionalProperty->MarkSetAndGetInitializedValuePointerToReplace(Container);
			}break;
			case EOperationType::Clear:
			{
				FPropertyEditScope PropertyEditScope{ OuterObject, Property, EPropertyChangeType::ValueSet };
				OptionalProperty->MarkUnset(Container);
			}break;
			default: checkNoEntry(); break;
			}
		}
		void Apply() const
		{
			if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				Apply_Array(ArrayProperty);
			}
			else if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
			{
				Apply_Set(SetProperty);
			}
			else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
			{
				Apply_Map(MapProperty);
			}
			else if (const FOptionalProperty* OptionalProperty = CastField<FOptionalProperty>(Property))
			{
				Apply_Optional(OptionalProperty);
			}
		}

		UObject* OuterObject = nullptr;
		const FProperty* Property = nullptr;
		void* Container = nullptr;
		EOperationType OperationType;

		int32 IndexA = INDEX_NONE;
		int32 IndexB = INDEX_NONE;
	};

	struct FPendingPropertyResetOperation
	{
		UObject* OuterObject = nullptr;
		const FProperty* Property = nullptr;
		void* PropertyContainer = nullptr;
		const void* PropertyContainer_CDO = nullptr;
		int32 ArrayIndex = INDEX_NONE;
	};

	static TArray<FPropertyOperation> PendingOperations;
	static TArray<FPendingPropertyResetOperation> PendingPropertyResetOperations;
	static TMap<FName, FImGuiPropertyTypeCustomization> PropertyTypeCustomizations;

	FORCEINLINE void QueueMoveOperation(UObject* Object, const FArrayProperty* Property, void* Container, int32 OldIndex, int32 NewIndex)
	{
		if (ensureAlways(OldIndex != INDEX_NONE && NewIndex != INDEX_NONE))
		{
			PendingOperations.Add(FPropertyOperation::MakeMoveOperation(Object, Property, Container, OldIndex, NewIndex));
		}
	}
	FORCEINLINE void QueueDuplicateOperation(UObject* Object, const FArrayProperty* Property, void* Container, int32 Index)
	{
		if (ensureAlways(Index != INDEX_NONE))
		{
			PendingOperations.Add(FPropertyOperation::MakeDuplicateOperation(Object, Property, Container, Index));
		}
	}
	FORCEINLINE void QueueInsertOperation(UObject* Object, const FProperty* Property, void* Container, int32 Index)
	{
		if (ensureAlways(Index != INDEX_NONE))
		{
			PendingOperations.Add(FPropertyOperation::MakeInsertOperation(Object, Property, Container, Index));
		}
	}
	FORCEINLINE void QueueDeleteOperation(UObject* Object, const FProperty* Property, void* Container, int32 Index)
	{
		if (ensureAlways(Index != INDEX_NONE))
		{
			PendingOperations.Add(FPropertyOperation::MakeDeleteOperation(Object, Property, Container, Index));
		}
	}
	FORCEINLINE void QueueClearOperation(UObject* Object, const FProperty* Property, void* Container)
	{
		PendingOperations.Add(FPropertyOperation::MakeClearOperation(Object, Property, Container));
	}
	FORCEINLINE void QueuePropertyResetOperation(UObject* Object, const FProperty* Property, void* Container, const void* Container_CDO, int32 ArrayIndex)
	{
		check(Object && Property && Container);
		PendingPropertyResetOperations.Emplace(Object, Property, Container, Container_CDO, ArrayIndex);
	}

	void FlushPendingOperations()
	{
		for (const auto& Operation : PendingOperations)
		{
			Operation.Apply();
		}
		PendingOperations.Reset();

		for (const auto& Operation : PendingPropertyResetOperations)
		{
#if WITH_EDITOR
			FScopedTransaction Transaction(NSLOCTEXT("PropertyEditor", "ResetToDefault", "Reset to Default"));
#endif

			{
				FPropertyEditScope PropertyEditScope{Operation.OuterObject, Operation.Property, EPropertyChangeType::ValueSet, false};

				ResetProperty(Operation.OuterObject, Operation.Property, Operation.PropertyContainer, Operation.PropertyContainer_CDO, Operation.ArrayIndex);
			}

			// clear map value property if using the same row
			if (const FMapProperty* OwnerMapProperty = Operation.Property->GetOwner<FMapProperty>())
			{
				if (OwnerMapProperty->KeyProp == Operation.Property)
				{
					const bool bResetValueProperty = !OwnerMapProperty->KeyProp->IsA<FStructProperty>() || IsSoftClassPathProperty(OwnerMapProperty->KeyProp);
					if (bResetValueProperty)
					{
						FPropertyEditScope PropertyEditScope{ Operation.OuterObject, OwnerMapProperty->ValueProp, EPropertyChangeType::ValueSet, false };

						ResetProperty(Operation.OuterObject, OwnerMapProperty->ValueProp, Operation.PropertyContainer, Operation.PropertyContainer_CDO, Operation.ArrayIndex);
					}
				}
			}
		}
		PendingPropertyResetOperations.Reset();
	}

	static FSlateColor GetRowBackgroundColor(int32 IndentLevel, bool IsHovered)
	{
		// based on `PropertyEditorConstants::GetRowBackgroundColor`

		int32 ColorIndex = 0;
		int32 Increment = 1;

		for (int i = 0; i < IndentLevel; ++i)
		{
			ColorIndex += Increment;

			if (ColorIndex == 0 || ColorIndex == 3)
			{
				Increment = -Increment;
			}
		}

		static const uint8 ColorOffsets[] =
		{
			0, 4, (4 + 2), (6 + 4), (10 + 6)
		};

		const FSlateColor BaseSlateColor = IsHovered ?
			FAppStyle::Get().GetSlateColor("Colors.Header") :
			FAppStyle::Get().GetSlateColor("Colors.Panel");

		const FColor BaseColor = BaseSlateColor.GetSpecifiedColor().ToFColor(true);

		const FColor ColorWithOffset(
			BaseColor.R + ColorOffsets[ColorIndex],
			BaseColor.G + ColorOffsets[ColorIndex],
			BaseColor.B + ColorOffsets[ColorIndex]);

		return FSlateColor(FLinearColor(ColorWithOffset));
	}

	static bool DrawArrayReorderButton(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, ImRect RowRect)
	{
		static constexpr const char* ArrayElementDragDropPayloadType = "ReorderArrayElement";
		struct FArrayElementReorderResult
		{
			const FArrayProperty* OwnerArrayProperty = nullptr;
			int32 SourceElementIndex = INDEX_NONE;
			bool bIsDragDropDst = false;
			bool bIsDragDropAccepted = false;
		};

		const FArrayProperty* ArrayProperty = Context.Property->GetOwner<FArrayProperty>();
		if (!ArrayProperty)
		{
			return false;
		}

		const bool bIsRowHovered = ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex();
		const float RowHeight = RowRect.GetSize().y;

		FArrayElementReorderResult Result{};

		if (bIsRowHovered || ImGui::IsDragDropActive())
		{
			float CursorPosX = ImGui::GetCursorPosX();

			float RestoreAlpha = ImGui::GetStyle().Alpha;
			if (ImGui::IsDragDropActive())
			{
				ImGui::GetStyle().Alpha = 0.f;
			}
			auto DragIcon = UImGuiSubsystem::Get()->RegisterOneFrameResource(IMGUI_ICON_BRUSH("VerticalBoxDragIndicatorShort"), FVector2f(6.f, 15.f));
			FImGui::OffsetCursorY(FMath::CeilToFloat((RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f) + 3.f); // TODO: should be 4px but using 3 to match TreeNode arrow
			FImGui::Button(Context.TickContext, "DragButton", DragIcon, FImGui::GetHoverOnlyButtonStyle(), ImVec4(2.f, 0.f, 0.f, 0.f));
			ImGui::GetStyle().Alpha = RestoreAlpha;

			if (ImGui::IsDragDropActive())
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_GrabHandClosed);
			}
			else if (ImGui::IsItemHovered())
			{
				ImGui::SetMouseCursor(ImGuiMouseCursor_GrabHand);
			}

			ImGui::PushFont(nullptr, 15.f);
			FImGui::PushComboListViewDropdownStyle(Context.TickContext, true);
			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers | ImGuiDragDropFlags_AcceptNoDrawDefaultRect))
			{
				FImGui::BeginComboListViewDropdownBody(Context.TickContext);

				FArrayElementReorderResult DragDropPayload{ ArrayProperty, ArrayIndex };
				ImGui::SetDragDropPayload(ArrayElementDragDropPayloadType, &DragDropPayload, sizeof(DragDropPayload));

				ImGui::Dummy(ImVec2());
				ImGui::TextUnformatted("    Cannot Place Row Here    ");
				ImGui::Dummy(ImVec2());

				FImGui::EndComboListViewDropdownBody(Context.TickContext);

				ImGui::EndDragDropSource();
			}
			FImGui::PopComboListViewDropdownStyle();

			// offset dst rects to match Slate styling
			ImRect DragDropTargetRect = RowRect;
			if (ImGui::IsDragDropActive() && ImGui::GetDragDropPayload())
			{
				if (ImGui::GetDragDropPayload()->IsDataType(ArrayElementDragDropPayloadType))
				{
					const FArrayElementReorderResult* ReorderOp = (FArrayElementReorderResult*)ImGui::GetDragDropPayload()->Data;
					if (ReorderOp->SourceElementIndex > ArrayIndex)
					{
						ImVec2 RectSize = DragDropTargetRect.GetSize();
						DragDropTargetRect.Min.y -= RectSize.y * 0.25f;
						DragDropTargetRect.Max.y = DragDropTargetRect.Min.y + RectSize.y + 1.f;
					}
					else
					{
						ImVec2 RectSize = DragDropTargetRect.GetSize();
						DragDropTargetRect.Min.y += RectSize.y * 0.25f;
						DragDropTargetRect.Max.y = DragDropTargetRect.Min.y + RectSize.y + 1.f;
					}
				}
			}
			//ImGui::GetWindowDrawList()->AddRect(DragDropTargetRect.Min, DragDropTargetRect.Max, 0xff00ff00);

			if (ImGui::BeginDragDropTargetCustom(DragDropTargetRect, ImGui::GetItemID()))
			{
				ImGuiDragDropFlags DragDropTargetFlags = ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoPreviewTooltip;
				if (const ImGuiPayload* DragDropPayload = ImGui::AcceptDragDropPayload(ArrayElementDragDropPayloadType, DragDropTargetFlags))
				{
					const FArrayElementReorderResult* ReorderOp = (FArrayElementReorderResult*)DragDropPayload->Data;

					Result.bIsDragDropDst = ReorderOp->OwnerArrayProperty == ArrayProperty && ReorderOp->SourceElementIndex != ArrayIndex;
					Result.SourceElementIndex = ReorderOp->SourceElementIndex;

					if (Result.bIsDragDropDst)
					{
						FImGui::PushComboListViewDropdownStyle(Context.TickContext, true);
						if (ImGui::BeginTooltip())
						{
							FImGui::BeginComboListViewDropdownBody(Context.TickContext);

							ImGui::Dummy(ImVec2());
							ImGui::TextUnformatted("    Place Row Here    ");
							ImGui::Dummy(ImVec2());

							FImGui::EndComboListViewDropdownBody(Context.TickContext);

							ImGui::EndTooltip();
						}
						FImGui::PopComboListViewDropdownStyle(Context.TickContext);

						if (ReorderOp->SourceElementIndex < ArrayIndex)
						{
							ImVec2 P0 = ImVec2(RowRect.Min.x, RowRect.Max.y + 1.f);
							ImVec2 P1 = RowRect.Max + ImVec2(0.f, 1.f);
							ImGui::GetWindowDrawList()->AddLine(P0, P1, ImGui::GetColorU32(ImGuiCol_NavCursor), 2.f);
						}
						else
						{
							ImVec2 P0 = RowRect.Min + ImVec2(0.f, 1.f);
							ImVec2 P1 = ImVec2(RowRect.Max.x, RowRect.Min.y + 1.f);
							ImGui::GetWindowDrawList()->AddLine(P0, P1, ImGui::GetColorU32(ImGuiCol_NavCursor), 2.f);
						}

						if (DragDropPayload->IsDelivery())
						{
							Result.bIsDragDropAccepted = true;
							Result.OwnerArrayProperty = ReorderOp->OwnerArrayProperty;
							Result.SourceElementIndex = ReorderOp->SourceElementIndex;
						}
					}
				}

				ImGui::EndDragDropTarget();
			}
			ImGui::PopFont();

			ImGui::SameLine();

			ImGui::SetCursorPosX(CursorPosX);
		}

		if (Result.bIsDragDropAccepted)
		{
			check(Context.OwnerPropertyContainer);
			QueueMoveOperation(Context.Object, ArrayProperty, Context.OwnerPropertyContainer, Result.SourceElementIndex, ArrayIndex);

			return true;
		}

		return false;
	}

	using FContainerHelperArg = TVariant<FScriptArrayHelper, FScriptSetHelper, FScriptMapHelper>;
	static bool DrawContainerHeaderWidget(const FImGuiPropertyDrawContext& Context, FContainerHelperArg ContainerHelper)
	{
		ImGuiTable* Table = ImGui::GetCurrentTable();

		// TODO: add clipping rect and ensure Add/Clear icons are visible at all times

		bool bShowIcons = true;
		int32 ElementCount = 0;
		if (const FScriptArrayHelper* ArrayHelper = ContainerHelper.TryGet<FScriptArrayHelper>())
		{
			ElementCount = ArrayHelper->Num();
			FImGui::TextBlockf(ElementCount > 0 ? "%i Array elements" : "%i Array element", ElementCount);

			bShowIcons = !Context.Property->HasAnyPropertyFlags(CPF_EditFixedSize);
		}
		else if (const FScriptSetHelper* SetHelper = ContainerHelper.TryGet<FScriptSetHelper>())
		{
			ElementCount = SetHelper->Num();
			FImGui::TextBlockf(ElementCount > 0 ? "%i Set elements" : "%i Set element", ElementCount);
		}
		else if (const FScriptMapHelper* MapHelper = ContainerHelper.TryGet<FScriptMapHelper>())
		{
			ElementCount = MapHelper->Num();
			FImGui::TextBlockf(ElementCount > 0 ? "%i Map elements" : "%i Map element", ElementCount);
		}

		if (!bShowIcons)
		{
			return false;
		}

		ImGui::SameLine();

		// TODO: layout fixes
		ImGui::SetCursorScreenPos(ImVec2(Table->Columns[Table->CurrentColumn].MinX + 128.f, ImGui::GetCursorScreenPos().y));

		FImGui::OffsetCursorY(2.f);
		auto AddElementIcon = UImGuiSubsystem::Get()->RegisterOneFrameResource(IMGUI_ICON_BRUSH("Icons.PlusCircle"), 16.f);
		auto ClearIcon = UImGuiSubsystem::Get()->RegisterOneFrameResource(IMGUI_ICON_BRUSH("Icons.Delete"), 16.f);
		bool bAddElementRequested = FImGui::Button(Context.TickContext, "AddElement", AddElementIcon, FImGui::GetSimpleButtonStyle(), ImVec4(1.f, 1.f, 1.f, 1.f));
		if (bAddElementRequested)
		{
			QueueInsertOperation(Context.Object, Context.Property, Context.Property->ContainerPtrToValuePtr<void>(Context.PropertyContainer), ElementCount);
		}

		FImGui::SameLine();
		FImGui::OffsetCursorY(2.f);
		bool bClearContainerRequested = FImGui::Button(Context.TickContext, "Clear", ClearIcon, FImGui::GetSimpleButtonStyle(), ImVec4(1.f, 1.f, 1.f, 1.f));
		if (bClearContainerRequested)
		{
			QueueClearOperation(Context.Object, Context.Property, Context.Property->ContainerPtrToValuePtr<void>(Context.PropertyContainer));
		}

		return bAddElementRequested || bClearContainerRequested;
	}

	static void DrawPropertyHeader_EmptyContainer(const FImGuiPropertyDrawContext& Context, FContainerHelperArg ContainerHelper)
	{
		ImGui::TableNextRow();

		FSlateColor RowColor = GetRowBackgroundColor(Context.IndentLevel, ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex());
		ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, FImGui::GetSlateColorU32(Context.TickContext, RowColor));

		ImGui::TableSetColumnIndex(0);
		ImGuiPropertyWidget::DrawRowIndent(Context);

		FImGui::OffsetCursorX(ImGui::GetStyle().IndentSpacing);
		FImGui::TextBlock(TCHAR_TO_UTF8(*Context.Property->GetName()));

		ImGui::TableSetColumnIndex(1);
		{
			FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);

			DrawContainerHeaderWidget(Context, ContainerHelper);
		}

		ImGui::TableSetColumnIndex(2);
		{
			if (ImGuiPropertyWidget::DrawResetIcon(Context, INDEX_NONE))
			{
			}
		}
	}

	FORCEINLINE static void DrawStructProperty(FImGuiPropertyDrawContext Context, int32 ArrayIndex)
	{
		const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);
		FImGuiPropertyTypeCustomization* PropertyCustomization = PropertyTypeCustomizations.Find(StructProperty->Struct->GetFName());

		if (PropertyCustomization && PropertyCustomization->CustomRowFunc)
		{
			PropertyCustomization->CustomRowFunc(Context, ArrayIndex);
		}
		else if (ImGuiPropertyWidget::DrawPropertyHeaderRow(Context, ArrayIndex))
		{
			if (PropertyCustomization && PropertyCustomization->GetSortedChildProperties)
				ImGuiPropertyWidget::DrawStructPropertyInner(Context, ArrayIndex, PropertyCustomization->GetSortedChildProperties(Context, ArrayIndex));
			else
				ImGuiPropertyWidget::DrawStructPropertyInner(Context, ArrayIndex);
		}
	}

	FORCEINLINE static void DrawObjectProperty(FImGuiPropertyDrawContext Context, int32 ArrayIndex)
	{
		const FObjectPropertyBase* ObjectProperty = CastFieldChecked<FObjectPropertyBase>(Context.Property);
		UObject* Object = ObjectProperty->GetObjectPropertyValue_InContainer(Context.PropertyContainer, IsStaticArrayProperty(ObjectProperty) ? ArrayIndex : 0);
		if (!Object)
		{
			ImGuiPropertyWidget::DrawPropertyWidgetRow(Context, ArrayIndex);
			return;
		}

		const UClass* Class = Object ? Object->GetClass() : ObjectProperty->PropertyClass.Get();
		FImGuiPropertyTypeCustomization* PropertyCustomization = PropertyTypeCustomizations.Find(Class->GetFName());

		if (PropertyCustomization && PropertyCustomization->CustomRowFunc)
		{
			PropertyCustomization->CustomRowFunc(Context, ArrayIndex);
		}
		else if (ImGuiPropertyWidget::DrawPropertyHeaderRow(Context, ArrayIndex))
		{
			if (PropertyCustomization && PropertyCustomization->GetSortedChildProperties)
				ImGuiPropertyWidget::DrawObjectPropertyInner(Context, ArrayIndex, PropertyCustomization->GetSortedChildProperties(Context, ArrayIndex));
			else
				ImGuiPropertyWidget::DrawObjectPropertyInner(Context, ArrayIndex);
		}
	}

	// TODO: better clipping support
	FORCEINLINE static bool AddInvisibleRow(float RowHeight)
	{
		ImRect RowRect;
		RowRect.Min.x = ImGui::GetCursorScreenPos().x;
		RowRect.Min.y = ImGui::GetCurrentTable()->RowPosY2 + 1.f;
		RowRect.Max.x = ImGui::GetCurrentWindow()->ParentWorkRect.Max.x;
		RowRect.Max.y = RowRect.Min.y + RowHeight;
		if (!ImGui::IsRectVisible(RowRect.Min, RowRect.Max))
		{
			ImGui::TableNextRow(ImGuiTableRowFlags_None, RowHeight);
			return true;
		}
		return false;
	}

	static void DrawPropertyRow_Map(FImGuiPropertyDrawContext Context, int32 ArrayIndex)
	{
		const FMapProperty* MapProperty = Context.Property->GetOwnerChecked<FMapProperty>();
		auto PairPtr = Context.PropertyContainer;
		auto PairPtr_CDO = Context.PropertyContainer_CDO;

		FStructProperty* KeyStructProperty = (IsAssetProperty(MapProperty->KeyProp) || IsSoftClassPathProperty(MapProperty->KeyProp)) ? nullptr : CastField<FStructProperty>(MapProperty->KeyProp);
		FStructProperty* ValueStructProperty = (IsAssetProperty(MapProperty->ValueProp) || IsSoftClassPathProperty(MapProperty->ValueProp)) ? nullptr : CastField<FStructProperty>(MapProperty->ValueProp);
		FObjectPropertyBase* ValueObjectProperty = IsInstancedProperty(MapProperty) ? CastField<FObjectPropertyBase>(MapProperty->ValueProp) : nullptr;
		if (KeyStructProperty)
		{
			//	> Collapsing Header: Element %i
			//		> Key (Type)
			//		> Value (Type)
			char LabelBuffer[32];
			FCStringAnsi::Snprintf(LabelBuffer, sizeof(LabelBuffer), "Element %i", ArrayIndex);
			if (ImGuiPropertyWidget::DrawCollapsingHeaderRow(Context, LabelBuffer, FSlateColor(EStyleColor::Recessed), FSlateColor(EStyleColor::Recessed)))
			{
				{
					FImGuiNamedScope KeyPropScope{ 1 };

					FImGuiPropertyDrawContext KeyPropContext = Context;
					KeyPropContext.SetInnerProperty(KeyStructProperty, PairPtr, PairPtr_CDO, Context.OwnerPropertyContainer);
					DrawStructProperty(KeyPropContext, ArrayIndex);
				}

				{
					FImGuiNamedScope ValuePropScope{ 2 };

					FImGuiPropertyDrawContext ValuePropContext = Context;
					ValuePropContext.SetInnerProperty(MapProperty->ValueProp, PairPtr, PairPtr_CDO, Context.OwnerPropertyContainer);
					if (ValueStructProperty)
					{
						DrawStructProperty(ValuePropContext, ArrayIndex);
					}
					else if (ValueObjectProperty)
					{
						DrawObjectProperty(ValuePropContext, ArrayIndex);
					}
					else
					{
						ImGuiPropertyWidget::DrawPropertyWidgetRow(ValuePropContext, ArrayIndex);
					}
				}
			}
		}
		else if (ValueStructProperty || ValueObjectProperty)
		{
			//	> Key Widget : Value Header Widget -> customized property header to look like this
			//		Value Members

			FImGuiPropertyDrawContext KeyPropContext = Context;
			KeyPropContext.SetInnerProperty(MapProperty->KeyProp, PairPtr, PairPtr_CDO, Context.OwnerPropertyContainer);
			KeyPropContext.IndentLevel -= 1;

			FImGuiPropertyDrawContext ValuePropContext = Context;
			ValuePropContext.SetInnerProperty(MapProperty->ValueProp, PairPtr, PairPtr_CDO, Context.OwnerPropertyContainer);
			ValuePropContext.IndentLevel -= 1;

			const float DesiredRowHeight = FMath::Max(KeyPropContext.RowHeight, ValuePropContext.RowHeight);
			ValuePropContext.RowHeight = DesiredRowHeight;

			FImGuiPropertyTypeCustomization* PropertyCustomization = nullptr;
			UObject* ValueObjectProperty_Value = nullptr;
			{
				FName PropertyNameForCustomization = NAME_None;
				if (ValueStructProperty)
				{
					PropertyNameForCustomization = ValueStructProperty->Struct->GetFName();
				}
				else if (ValueObjectProperty)
				{
					ValueObjectProperty_Value = ValueObjectProperty->GetObjectPropertyValue_InContainer(ValuePropContext.PropertyContainer, 0);
					PropertyNameForCustomization = ValueObjectProperty_Value ? ValueObjectProperty_Value->GetClass()->GetFName() : ValueObjectProperty->PropertyClass->GetFName();
				}

				PropertyCustomization = PropertyTypeCustomizations.Find(PropertyNameForCustomization);
			}

			bool bShowChildProperties = false;
			{
				FImGuiScopedRevertDisabledState RevertDisabledState{};

				if (PropertyCustomization && PropertyCustomization->CustomHeaderContentFunc)
				{
					bShowChildProperties = PropertyCustomization->CustomHeaderContentFunc(ValuePropContext, ArrayIndex, true);
					if (!ImGui::GetCurrentWindow()->DC.IsSameLine)
					{
						ImGui::SameLine();
					}
				}
				else if (!ValueObjectProperty || ValueObjectProperty_Value)
				{
					bShowChildProperties = ImGuiPropertyWidget::BeginPropertyHeaderRow(ValuePropContext, ArrayIndex);
				}
				else
				{
					ImGuiPropertyWidget::BeginPropertyWidgetRow(ValuePropContext, ArrayIndex);
				}
			}

			if (KeyPropContext.RowHeight != DesiredRowHeight)
			{
				ensure(DesiredRowHeight > KeyPropContext.RowHeight);
				FImGui::OffsetCursorY(FMath::CeilToFloat((DesiredRowHeight - KeyPropContext.RowHeight) * 0.5f));
				KeyPropContext.RowHeight = DesiredRowHeight;
			}
			{
				FImGuiNamedScope KeyPropScope{ 1 };
				ImGuiPropertyWidget::DrawPropertyWidget(KeyPropContext, 0);
			}

			ImGui::TableSetColumnIndex(1);
			{
				FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);
				const float AvailableContentWidth = ImGui::GetColumnWidth() - ImGuiPropertyWidget::ContainerContextMenuButtonWidth;

				if (ValueStructProperty)
				{
					if (PropertyCustomization && PropertyCustomization->CustomValueContentFunc)
					{
						PropertyCustomization->CustomValueContentFunc(ValuePropContext, ArrayIndex, AvailableContentWidth);
					}
					else
					{
						ImGui::BeginGroup();
						FImGui::OffsetCursorY(FMath::CeilToFloat((ValuePropContext.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));

						int32 MemberCount = 0;
						for (TFieldIterator<FProperty> It(ValueStructProperty->Struct); It; ++It)
						{
							MemberCount++;
						}
						FImGui::TextBlockf(MemberCount > 1 ? "%i members" : "%i member", MemberCount);

						ImGui::EndGroup();
					}

					ImGui::SameLine();
				}
				else if (ValueObjectProperty)
				{
					if (PropertyCustomization && PropertyCustomization->CustomValueContentFunc)
					{
						PropertyCustomization->CustomValueContentFunc(ValuePropContext, ArrayIndex, AvailableContentWidth);
					}
					else
					{
						ImGui::BeginGroup();
						FImGui::OffsetCursorY(FMath::CeilToFloat((ValuePropContext.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));

						ImGuiPropertyWidget::DrawPropertyWidget(ValuePropContext, 0, AvailableContentWidth);

						ImGui::EndGroup();
					}

					ImGui::SameLine();
				}

				if (ImGuiPropertyWidget::DrawContainerContextMenuWidget(KeyPropContext, ArrayIndex))
				{
				}
			}

			ImGui::TableSetColumnIndex(2);
			{
				KeyPropContext.RowHeight = FMath::Max(ValuePropContext.RowHeight, KeyPropContext.RowHeight);
				ValuePropContext.RowHeight = KeyPropContext.RowHeight;

				if (IsPropertyIdentical(KeyPropContext.Property, KeyPropContext.PropertyContainer, KeyPropContext.PropertyContainer_CDO, 0))
				{
					if (ImGuiPropertyWidget::DrawResetIcon(ValuePropContext, ArrayIndex))
					{
					}
				}
				else if (ImGuiPropertyWidget::DrawResetIcon(KeyPropContext, ArrayIndex))
				{
				}
			}

			if (bShowChildProperties)
			{
				if (ValueStructProperty)
				{
					if (PropertyCustomization && PropertyCustomization->GetSortedChildProperties)
						ImGuiPropertyWidget::DrawStructPropertyInner(ValuePropContext, ArrayIndex, PropertyCustomization->GetSortedChildProperties(ValuePropContext, ArrayIndex));
					else
						ImGuiPropertyWidget::DrawStructPropertyInner(ValuePropContext, ArrayIndex);
				}
				else
				{
					if (PropertyCustomization && PropertyCustomization->GetSortedChildProperties)
						ImGuiPropertyWidget::DrawObjectPropertyInner(ValuePropContext, ArrayIndex, PropertyCustomization->GetSortedChildProperties(ValuePropContext, ArrayIndex));
					else
						ImGuiPropertyWidget::DrawObjectPropertyInner(ValuePropContext, ArrayIndex);
				}
			}
		}
		else
		{
			//	Key Widget : Value Widget

			Context.RowHeight = FMath::Max(ImGuiPropertyWidget::GetDesiredRowHeight(MapProperty->KeyProp), ImGuiPropertyWidget::GetDesiredRowHeight(MapProperty->ValueProp));

			FImGuiPropertyDrawContext KeyPropContext = Context;
			KeyPropContext.SetInnerProperty(MapProperty->KeyProp, PairPtr, PairPtr_CDO, Context.OwnerPropertyContainer);

			FImGuiPropertyDrawContext ValuePropContext = Context;
			ValuePropContext.SetInnerProperty(MapProperty->ValueProp, PairPtr, PairPtr_CDO, Context.OwnerPropertyContainer);

			// TODO: better clipping support
			if (AddInvisibleRow(Context.RowHeight))
			{
				return;
			}

			ImGui::TableNextRow();

			FSlateColor RowColor = GetRowBackgroundColor(Context.IndentLevel, ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex());
			ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, FImGui::GetSlateColorU32(Context.TickContext, RowColor));

			ImGui::TableSetColumnIndex(0);
			ImGuiPropertyWidget::DrawRowIndent(Context);
			FImGui::OffsetCursorX(ImGui::GetStyle().IndentSpacing);
			{
				FImGuiNamedScope KeyPropScope{ 1 };

				float DesiredRowHeight = ImGuiPropertyWidget::GetDesiredRowHeight(MapProperty->KeyProp);
				FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - DesiredRowHeight) * 0.5f));

				ImGuiPropertyWidget::DrawPropertyWidget(KeyPropContext, 0);
			}

			ImGui::TableSetColumnIndex(1);
			{
				FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);

				FImGuiNamedScope ValuePropScope{ 2 };

				ImGui::BeginGroup();
				float DesiredRowHeight = ImGuiPropertyWidget::GetDesiredRowHeight(MapProperty->ValueProp);
				FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - DesiredRowHeight) * 0.5f));

				const float AvailableContentWidth = ImGui::GetColumnWidth() - ImGuiPropertyWidget::ContainerContextMenuButtonWidth;
				ImGuiPropertyWidget::DrawPropertyWidget(ValuePropContext, 0, AvailableContentWidth);
				ImGui::EndGroup();

				ImGui::SameLine();

				if (ImGuiPropertyWidget::DrawContainerContextMenuWidget(Context, ArrayIndex))
				{
				}
			}

			ImGui::TableSetColumnIndex(2);
			{
				KeyPropContext.RowHeight = Context.RowHeight;
				ValuePropContext.RowHeight = Context.RowHeight;

				if (IsPropertyIdentical(KeyPropContext.Property, KeyPropContext.PropertyContainer, KeyPropContext.PropertyContainer_CDO, 0))
				{
					if (ImGuiPropertyWidget::DrawResetIcon(ValuePropContext, ArrayIndex))
					{
					}
				}
				else if (ImGuiPropertyWidget::DrawResetIcon(KeyPropContext, ArrayIndex))
				{
				}
			}
		}
	}

	static void DrawPropertyRow_Optional(FImGuiPropertyDrawContext Context)
	{
		const FOptionalProperty* OptionalProperty = CastFieldChecked<FOptionalProperty>(Context.Property);

		void* OptionalContainer = OptionalProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer);
		const void* OptionalContainer_CDO = Context.PropertyContainer_CDO ? OptionalProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO) : nullptr;

		const FProperty* ValueProperty = OptionalProperty->GetValueProperty();
		const FStructProperty* ValueStructProperty = (IsAssetProperty(ValueProperty) || IsSoftClassPathProperty(ValueProperty)) ? nullptr : CastField<FStructProperty>(ValueProperty);
		const FObjectProperty* ValueObjectProperty = IsInstancedProperty(OptionalProperty) ? CastField<FObjectProperty>(ValueProperty) : nullptr;
		const bool bIsValueSet = OptionalProperty->IsSet(OptionalContainer);

		Context.RowHeight = ImGuiPropertyWidget::GetDesiredRowHeight(ValueProperty);

		FImGuiPropertyDrawContext ValuePropContext = Context;
		ValuePropContext.Property = ValueProperty;
		ValuePropContext.PropertyContainer = OptionalProperty->GetValuePointerForReplaceIfSet(OptionalContainer);
		ValuePropContext.PropertyContainer_CDO = OptionalContainer_CDO ? OptionalProperty->GetValuePointerForReadIfSet(OptionalContainer_CDO) : nullptr;
		ValuePropContext.OwnerPropertyContainer = OptionalContainer;
		if (!ValuePropContext.PropertyContainer_CDO)
		{
			ValuePropContext.PropertyContainer_CDO = GetPropertyDefaultValue(ValueProperty);
		}

		UObject* ObjectProperty_Value = nullptr;
		FName PropertyNameForCustomization = NAME_None;
		if (bIsValueSet)
		{
			if (ValueStructProperty)
			{
				PropertyNameForCustomization = ValueStructProperty->Struct->GetFName();
			}
			else if (ValueObjectProperty)
			{
				ObjectProperty_Value = ValueObjectProperty->GetObjectPropertyValue_InContainer(ValuePropContext.PropertyContainer, 0);
				PropertyNameForCustomization = ObjectProperty_Value ? ObjectProperty_Value->GetClass()->GetFName() : ValueObjectProperty->PropertyClass->GetFName();
			}
		}

		char LabelBuffer[128] = { 0 };
		FCStringAnsi::Snprintf(LabelBuffer, sizeof(LabelBuffer), "%s", TCHAR_TO_UTF8(*OptionalProperty->GetName()));

		if (bIsValueSet && (ValueStructProperty || ObjectProperty_Value))
		{
			FImGuiPropertyTypeCustomization* PropertyCustomization = PropertyTypeCustomizations.Find(PropertyNameForCustomization);
			bool bShowChildProperties = false;
			{
				FImGuiScopedRevertDisabledState RevertDisabledState{};

				if (PropertyCustomization && PropertyCustomization->CustomHeaderContentFunc)
				{
					bShowChildProperties = PropertyCustomization->CustomHeaderContentFunc(ValuePropContext, INDEX_NONE, true);
				}
				else
				{
					bShowChildProperties = ImGuiPropertyWidget::BeginPropertyHeaderRow(ValuePropContext, INDEX_NONE);
				}
			}

			// NOTE: Start a new group to avoid leaking line height to subsequent columns
			// similar to what `BeginPropertyHeaderRow` does to patch `PrevLineTextBaseOffset`
			ImGui::BeginGroup();
			FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));
			FImGui::TextBlock(LabelBuffer);
			ImGui::EndGroup();

			ImGui::TableSetColumnIndex(1);
			{
				const float AvailableContentWidth = ImGui::GetColumnWidth() - ImGuiPropertyWidget::ContainerContextMenuButtonWidth_Optional;
				FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);

				if (PropertyCustomization && PropertyCustomization->CustomValueContentFunc)
				{
					PropertyCustomization->CustomValueContentFunc(ValuePropContext, INDEX_NONE, AvailableContentWidth);
				}
				else if (ValueStructProperty)
				{
					ImGui::BeginGroup();
					FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));

					int32 MemberCount = 0;
					for (TFieldIterator<FProperty> It(ValueStructProperty->Struct); It; ++It)
					{
						MemberCount++;
					}
					FImGui::TextBlockf(MemberCount > 1 ? "%i members" : "%i member", MemberCount);

					ImGui::EndGroup();
				}
				else if (ValueObjectProperty)
				{
					ImGui::BeginGroup();
					FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));

					ImGuiPropertyWidget::DrawPropertyWidget(ValuePropContext, 0, AvailableContentWidth);

					ImGui::EndGroup();
				}

				ImGui::SameLine();

				if (ImGuiPropertyWidget::DrawContainerContextMenuWidget(ValuePropContext, INDEX_NONE))
				{
				}
			}

			ImGui::TableSetColumnIndex(2);
			{
				if (ImGuiPropertyWidget::DrawResetIcon(ValuePropContext, INDEX_NONE))
				{
				}
			}

			if (bShowChildProperties)
			{
				if (ValueStructProperty)
				{
					if (PropertyCustomization && PropertyCustomization->GetSortedChildProperties)
						ImGuiPropertyWidget::DrawStructPropertyInner(ValuePropContext, INDEX_NONE, PropertyCustomization->GetSortedChildProperties(ValuePropContext, INDEX_NONE));
					else
						ImGuiPropertyWidget::DrawStructPropertyInner(ValuePropContext, INDEX_NONE);
				}
				else
				{
					if (PropertyCustomization && PropertyCustomization->GetSortedChildProperties)
						ImGuiPropertyWidget::DrawObjectPropertyInner(ValuePropContext, INDEX_NONE, PropertyCustomization->GetSortedChildProperties(ValuePropContext, INDEX_NONE));
					else
						ImGuiPropertyWidget::DrawObjectPropertyInner(ValuePropContext, INDEX_NONE);
				}
			}
		}
		else
		{
			ImGuiPropertyWidget::BeginPropertyWidgetRow(Context, INDEX_NONE);

			{
				FImGuiScopedRevertDisabledState RevertDisabledState{};

				FImGui::TextBlock(LabelBuffer);
			}

			ImGui::TableSetColumnIndex(1);
			{
				FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);
				const float AvailableContentWidth = ImGui::GetColumnWidth() - ImGuiPropertyWidget::ContainerContextMenuButtonWidth_Optional;

				if (bIsValueSet)
				{
					ImGuiPropertyWidget::DrawPropertyWidget(ValuePropContext, INDEX_NONE, AvailableContentWidth);
				}

				ImGui::SameLine();

				if (ImGuiPropertyWidget::DrawContainerContextMenuWidget(ValuePropContext, INDEX_NONE))
				{
				}
			}

			ImGui::TableSetColumnIndex(2);
			{
				if (ImGuiPropertyWidget::DrawResetIcon(bIsValueSet ? ValuePropContext : Context, INDEX_NONE))
				{
				}
			}
		}
	}

	struct FEnumEntry
	{
		FAnsiString DisplayText;
		FAnsiString TooltipText;
		bool bHidden = false;
	};
	static TMap<const UEnum*, TArray<FEnumEntry>> CachedEnums;

	static TArray<FEnumEntry>* CacheEnumClass(TNonNullPtr<const UEnum> EnumClass)
	{
		auto& NewData = CachedEnums.Add(EnumClass, TArray<FEnumEntry>());
		NewData.Reserve(EnumClass->NumEnums());
		for (int32 EnumIndex = 0; EnumIndex < EnumClass->NumEnums(); ++EnumIndex)
		{
			FEnumEntry& Entry = NewData.AddDefaulted_GetRef();
			Entry.DisplayText = FAnsiString(*EnumClass->GetDisplayNameTextByIndex(EnumIndex).ToString());

#if WITH_METADATA
			FText TooltipText = EnumClass->GetToolTipTextByIndex(EnumIndex);
			if (!TooltipText.IsEmpty())
			{
				Entry.TooltipText = FAnsiString(*TooltipText.ToString());
			}
			Entry.bHidden = EnumClass->HasMetaData(TEXT("Hidden"), EnumIndex) || EnumClass->HasMetaData(TEXT("Spacer"), EnumIndex);
#endif

			if (Entry.TooltipText.IsEmpty())
			{
				Entry.TooltipText = Entry.DisplayText;
			}
		}
		return &NewData;
	}

	static const char* GetEnumDisplayText(TNonNullPtr<const UEnum> EnumClass, int32 EnumIndex)
	{
		const TArray<FEnumEntry>* CachedData = CachedEnums.Find(EnumClass);
		if (!CachedData)
		{
			CachedData = CacheEnumClass(EnumClass);
		}
		const TArray<FEnumEntry>& EnumData = *CachedData;

		if (EnumData.IsValidIndex(EnumIndex))
		{
			return *EnumData[EnumIndex].DisplayText;
		}

		return nullptr;
	}

	static bool EnumWidget(FImGuiTickContext* Context, const UEnum* EnumClass, int32& SelectedIndex)
	{
		const TArray<FEnumEntry>* CachedData = CachedEnums.Find(EnumClass);
		if (!CachedData)
		{
			CachedData = CacheEnumClass(EnumClass);
		}
		const TArray<FEnumEntry>& EnumData = *CachedData;

		const char* PreviewText = EnumData.IsValidIndex(SelectedIndex) ? *EnumData[SelectedIndex].DisplayText : "None";
		const char* TooltipText = EnumData.IsValidIndex(SelectedIndex) ? *EnumData[SelectedIndex].TooltipText : "";

		const int32 PreviousSelection = SelectedIndex;

		FImGui::PushComboListViewDropdownStyle(Context, /*bNormalDropdown=*/false);
		if (FImGui::BeginCombo(Context, "##ComboBox", PreviewText, FImGui::GetComboButtonStyle()))
		{
			FImGui::BeginComboListViewDropdownBody(Context);

			auto ComboListSelectable = [](bool bWasSelected, const FAnsiString& Text, const FAnsiString& TooltipText)
				{
					// TODO: ideally would prefer Selectable with custom text padding but that does not exist
					// need something like SelectableTextAlign but using absolute unit otherwise list can misalign
					float CursorPosX = ImGui::GetCursorPosX();
					bool bSelected = ImGui::Selectable("", bWasSelected);

					if (ImGui::IsWindowAppearing() && bWasSelected)
					{
						ImGui::ScrollToItem();
						ImGui::SetItemDefaultFocus();
					}

					if (TooltipText.Len() > 0)
					{
						FImGui::SetItemTooltip(*TooltipText);
					}

					ImGui::SameLine(); ImGui::SetCursorPosX(CursorPosX + ImGui::GetStyle().ItemSpacing.x);
					ImGui::TextUnformatted(*Text);
					ImGui::SameLine(); ImGui::Dummy(ImVec2());

					return bSelected;
				};

			for (int32 EnumIndex = 0; EnumIndex < EnumData.Num() - 1; ++EnumIndex)
			{
				bool bHidden = EnumData[EnumIndex].bHidden;
				if (bHidden)
				{
					continue;
				}

				FImGuiNamedScope Scope{ EnumIndex };

				if (ComboListSelectable(EnumIndex == SelectedIndex, EnumData[EnumIndex].DisplayText, EnumData[EnumIndex].TooltipText))
				{
					SelectedIndex = EnumIndex;
				}
			}

			FImGui::EndComboListViewDropdownBody(Context);
			ImGui::EndCombo();
		}
		FImGui::PopComboListViewDropdownStyle(Context);

		if (FCStringAnsi::Strlen(TooltipText) > 0)
		{
			FImGui::SetItemTooltip(TooltipText);
		}

		return (PreviousSelection != SelectedIndex);
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////

namespace ImGuiPropertyUtils
{
#if WITH_METADATA
	FORCEINLINE const UClass* FindClass(const FString& InClassName)
	{
		if (InClassName.IsEmpty())
		{
			return nullptr;
		}

		const UClass* Class = UClass::TryFindTypeSlow<const UClass>(InClassName, EFindFirstObjectOptions::EnsureIfAmbiguous);
		if (!Class)
		{
			Class = LoadObject<const UClass>(nullptr, *InClassName);
		}
		return Class;
	};

	TArray<const UClass*> GetClassesFromMetadataString(const FString& MetadataString)
	{
		TArray<const UClass*> Classes;

		if (MetadataString.IsEmpty())
		{
			return TArray<const UClass*>();
		}

		TArray<FString> ClassNames;
		MetadataString.ParseIntoArrayWS(ClassNames, TEXT(","), true);

		Classes.Reserve(ClassNames.Num());
		for (const FString& ClassName : ClassNames)
		{
			const UClass* Class = FindClass(ClassName);
			if (!Class)
			{
				continue;
			}

			// If the class is an interface, expand it to be all classes in memory that implement the class.
			if (Class->HasAnyClassFlags(CLASS_Interface))
			{
				for (TObjectIterator<UClass> ClassIt; ClassIt; ++ClassIt)
				{
					const UClass* ClassWithInterface = (*ClassIt);
					if (ClassWithInterface->ImplementsInterface(Class))
					{
						Classes.Add(ClassWithInterface);
					}
				}
			}
			else
			{
				Classes.Add(Class);
			}
		}
		return Classes;
	}

	static FName GetPropertyOptionsMetaDataKey(const FProperty* Property)
	{
		// Only string and name properties can have options
		if (Property->IsA<FStrProperty>() || Property->IsA<FNameProperty>())
		{
			const FProperty* OwnerProperty = Property->GetOwnerProperty();
			static const FName GetOptionsName("GetOptions");
			if (OwnerProperty->HasMetaData(GetOptionsName))
			{
				return GetOptionsName;
			}

			// Map properties can have separate options for keys and values
			const FMapProperty* MapProperty = CastField<FMapProperty>(OwnerProperty);
			if (MapProperty)
			{
				static const FName GetKeyOptionsName("GetKeyOptions");
				if (MapProperty->HasMetaData(GetKeyOptionsName) && MapProperty->GetKeyProperty() == Property)
				{
					return GetKeyOptionsName;
				}

				static const FName GetValueOptionsName("GetValueOptions");
				if (MapProperty->HasMetaData(GetValueOptionsName) && MapProperty->GetValueProperty() == Property)
				{
					return GetValueOptionsName;
				}
			}
		}
		return NAME_None;
	}
#endif //#if WITH_METADATA

	const void* GetPropertyDefaultValue(TNonNullPtr<const FProperty> Property)
	{
		// TODO: the memory is not freed atm
		static TMap<uint32, const void*> DefaultValues;

		uint32 Key = 0;
		if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			Key = GetTypeHash(StructProperty->Struct);
		}
		else
		{
			Key = GetTypeHash(Property->GetClass());
		}

		auto ExistingValue = DefaultValues.Find(Key);
		if (!ExistingValue)
		{
			void* DefaultValue = FMemory::Malloc(Property->GetSize(), Property->GetMinAlignment());
			Property->InitializeValue(DefaultValue);
			ExistingValue = &DefaultValues.Add(Key, DefaultValue);
		}
		return *ExistingValue;
	}

	bool TrySetPropertyValue(TNonNullPtr<UObject> Object, TNonNullPtr<const FProperty> Property, void* PropertyContainer, int32 ArrayIndex, const void* Value, const void* OwnerPropertyContainer)
	{
		if (CanSetPropertyValue(Property, Value, OwnerPropertyContainer))
		{
			ImGuiPropertyWidgetUtils::FPropertyEditScope PropertyEditScope{ Object, Property, EPropertyChangeType::ValueSet };

			Property->SetSingleValue_InContainer(PropertyContainer, Value, ArrayIndex);

			return true;
		}
		else
		{
			ImGuiPropertyWidgetUtils::ShowError_FailedEdit_DuplicateEntry(IsSetProperty(Property->GetOwner<FProperty>()));
			return false;
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////

FImGuiPropertyWidget FImGuiPropertyWidget::MakeWidget()
{
	FImGuiPropertyWidget Widget{};
	return Widget;
}

void FImGuiPropertyWidget::SetObject(UObject* Object)
{
	LLM_SCOPE_BYNAME("ImGui/PropertyWidget/SetObject");

	UObject* PrevObject = ObjectPtr.Get();
	if (PrevObject == Object)
	{
		return;
	}

	ClearScratchData();

	ObjectPtr = Object;
	Categories.Reset();

	if (!Object)
	{
		return;
	}

	for (TFieldIterator<FProperty> PropIt(Object->GetClass()); PropIt; ++PropIt)
	{
		FProperty* Property = *PropIt;

		if (!Property->HasAnyPropertyFlags(CPF_Edit) || Property->HasAnyPropertyFlags(CPF_DisableEditOnInstance))
		{
			continue;
		}

		FAnsiString PropertyCategory;
#if WITH_EDITORONLY_DATA
		PropertyCategory = FAnsiString(*Property->GetMetaData(TEXT("Category")));
#endif
		if (PropertyCategory.IsEmpty())
		{
			PropertyCategory = "Default";
		}

		FPropertyCategory* Category = Categories.FindByKey(PropertyCategory);
		if (!Category)
		{
			Category = &Categories.Emplace_GetRef(PropertyCategory);
		}

		const bool bUseAdvancedDisplay = Property->HasAnyPropertyFlags(CPF_AdvancedDisplay);
		if (bUseAdvancedDisplay && Category->AdvancedPropertyStartIndex == INDEX_NONE)
		{
			Category->AdvancedPropertyStartIndex = Category->Properties.Num();
		}

		if (bUseAdvancedDisplay || Category->AdvancedPropertyStartIndex == INDEX_NONE)
		{
			Category->Properties.Add(Property);
		}
		else
		{
			Category->AdvancedPropertyStartIndex = Category->Properties.Insert(Property, Category->AdvancedPropertyStartIndex) + 1;
		}
	}
}

bool FImGuiPropertyWidget::Draw(FImGuiTickContext* Context, const char* Label)
{
	DECLARE_SCOPE_CYCLE_COUNTER(TEXT("PropertyWidget::Draw"), STAT_ImGuiDraw, STATGROUP_ImGui);
	LLM_SCOPE_BYNAME("ImGui/PropertyWidget/DrawWidget");

	FImGuiTickScope TickScope{ Context };
	FImGuiNamedScope Scope{ Label };

	UObject* Object = ObjectPtr.Get();
	UObject* Object_CDO = Object ? Object->GetClass()->GetDefaultObject() : nullptr;
	if (!Object_CDO)
	{
		return false;
	}

	FImGuiPropertyDrawContext DrawContext{};
	DrawContext.Widget = this;
	DrawContext.Object = Object;
	DrawContext.TickContext = Context;
	DrawContext.Object_CDO = Object_CDO;
	DrawContext.PropertyContainer = Object;
	DrawContext.PropertyContainer_CDO = Object_CDO;
	DrawContext.RowHeight = ImGuiPropertyWidget::DefaultRowHeight;

	ImGui::PushFont(nullptr, 13.f);
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.f);
	ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(3.f, 4.f));
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(4.f, 3.f));
	ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, ImGui::GetStyle().IndentSpacing + 3.f);
	ImGui::PushStyleColor(ImGuiCol_Text, 0xFFBEBEBE);
	ImGui::PushStyleColor(ImGuiCol_Header, 0);
	ImGui::PushStyleColor(ImGuiCol_HeaderActive, 0);
	ImGui::PushStyleColor(ImGuiCol_HeaderHovered, 0);
	ImGui::PushStyleColor(ImGuiCol_SeparatorActive, FImGui::GetSlateColorVec4(Context, EStyleColor::Recessed));
	ImGui::PushStyleColor(ImGuiCol_TableBorderLight, FImGui::GetSlateColorVec4(Context, EStyleColor::Recessed));
	ImGui::PushStyleColor(ImGuiCol_TableBorderStrong, FImGui::GetSlateColorVec4(Context, EStyleColor::Recessed));
	ImGui::PushStyleColor(ImGuiCol_SeparatorHovered, FImGui::GetSlateColorVec4(Context, EStyleColor::Recessed));
	if (ImGui::BeginTable("PropertiesTable", 3, ImGuiTableFlags_BordersInner | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_Resizable))
	{
		ImGui::TableSetupColumn("Label");
		ImGui::TableSetupColumn("Widget");
		ImGui::TableSetupColumn("Reset");

		FSlateColor AdvancedRowColor = ImGuiPropertyWidgetUtils::GetRowBackgroundColor(0, true);
		FSlateColor AdvancedRowColorHovered = ImGuiPropertyWidgetUtils::GetRowBackgroundColor(0, false);

		for (const auto& Category : Categories)
		{
			if (ImGuiPropertyWidget::DrawCollapsingHeaderRow(DrawContext, *Category.Name, FSlateColor(EStyleColor::Header), FSlateColor(EStyleColor::Header)))
			{
				FImGuiNamedScope CategoryScope{ *Category.Name };

				for (int32 PropertyIndex = 0; PropertyIndex < Category.Properties.Num(); ++PropertyIndex)
				{
					const FProperty* Property = Category.Properties[PropertyIndex];

					if (PropertyIndex == Category.AdvancedPropertyStartIndex)
					{
						if (!ImGuiPropertyWidget::DrawCollapsingHeaderRow(DrawContext, "Advanced", AdvancedRowColor, AdvancedRowColorHovered, 0xFFBEBEBE))
						{
							break;
						}
					}

					DrawContext.Property = Property;
					ImGuiPropertyWidget::DrawRow(DrawContext, INDEX_NONE);
				}
			}
		}

		ImGui::EndTable();
	}
	ImGui::PopFont();
	ImGui::PopStyleVar(5);
	ImGui::PopStyleColor(8);

	ImGuiPropertyWidgetUtils::FlushPendingOperations();

	for (const auto& ScratchDataKey : WidgetScratchDataPendingDelete)
	{
		if (auto* ExistingData = WidgetScratchData.Find(ScratchDataKey))
		{
			ExistingData->Release();
			WidgetScratchData.Remove(ScratchDataKey);
		}
	}
	WidgetScratchDataPendingDelete.Reset();

	return false;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////

namespace ImGuiPropertyWidget
{
	using namespace ImGuiPropertyUtils;

	void RegisterCustomPropertyTypeLayout(FName PropertyTypeName, FImGuiPropertyTypeCustomization Customization)
	{
		ImGuiPropertyWidgetUtils::PropertyTypeCustomizations.FindOrAdd(PropertyTypeName) = MoveTemp(Customization);
	}
	void UnregisterCustomPropertyTypeLayout(FName PropertyTypeName)
	{
		ImGuiPropertyWidgetUtils::PropertyTypeCustomizations.Remove(PropertyTypeName);
	}

	float GetDesiredRowHeight(TNonNullPtr<const FProperty> Property)
	{
		float RowHeight = DefaultRowHeight;
		if (IsAssetProperty(Property))
		{
			RowHeight = AssetPropertyRowHeight;
		}
		else if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			const FImGuiPropertyTypeCustomization* PropertyCustomization = ImGuiPropertyWidgetUtils::PropertyTypeCustomizations.Find(StructProperty->Struct->GetFName());
			if (PropertyCustomization && PropertyCustomization->GetDesiredRowHeight)
			{
				RowHeight = PropertyCustomization->GetDesiredRowHeight(Property);
			}
		}
		return RowHeight;
	}

	bool BeginPropertyHeaderRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		FImGuiTickScope TickScope{ Context.TickContext };

		ImGui::TableNextRow();
		const bool bIsRowHovered = ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex();

		FSlateColor RowColor = ImGuiPropertyWidgetUtils::GetRowBackgroundColor(Context.IndentLevel, bIsRowHovered);
		ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, FImGui::GetSlateColorU32(Context.TickContext, RowColor));

		ImGui::TableSetColumnIndex(0);
		DrawRowIndent(Context);
		ImRect RowRect;
		RowRect.Min.x = ImGui::GetCursorScreenPos().x;
		RowRect.Min.y = ImGui::GetCurrentTable()->RowPosY1 + 1.f;
		RowRect.Max.x = ImGui::GetCurrentWindow()->ParentWorkRect.Max.x;
		RowRect.Max.y = RowRect.Min.y + Context.RowHeight;

		if (ImGuiPropertyWidgetUtils::DrawArrayReorderButton(Context, ArrayIndex, RowRect))
		{
		}

		float CursorX = ImGui::GetCursorPosX();

		bool bShowChildProperties = false;
		//ImGui::BeginGroup();
		{
			float OriginalWorkRectMinX = ImGui::GetCurrentWindow()->ParentWorkRect.Min.x;
			ImGui::GetCurrentWindow()->ParentWorkRect.Min.x = ImGui::GetCursorScreenPos().x;
			ImGui::SetCursorPosX(CursorX + 3.f);

			ImGui::PushStyleVarY(ImGuiStyleVar_FramePadding, ImGui::GetStyle().FramePadding.y + (Context.RowHeight - DefaultRowHeight) * 0.5f);
			bShowChildProperties = ImGui::CollapsingHeader("##Header", ImGuiTreeNodeFlags_AllowOverlap | ImGuiTreeNodeFlags_SpanAllColumns | ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_OpenOnArrow);
			ImGui::PopStyleVar();
			ImGui::GetCurrentWindow()->ParentWorkRect.Min.x = OriginalWorkRectMinX;

			// HACK: ensure base offset is consistent with `BeginPropertyWidgetRow`
			// We modify FramePadding just to align the header widget correctly, we don't care about line size
			ImGui::GetCurrentWindow()->DC.PrevLineTextBaseOffset = ImGui::GetStyle().FramePadding.y;
		}
		//ImGui::EndGroup();

		ImGui::SameLine();
		ImGui::SetCursorPosX(CursorX + ImGui::GetStyle().IndentSpacing);

		return bShowChildProperties;
	}

	void BeginPropertyWidgetRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		FImGuiTickScope TickScope{ Context.TickContext };

		ImGui::TableNextRow();
		const bool bIsRowHovered = ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex();

		FSlateColor RowColor = ImGuiPropertyWidgetUtils::GetRowBackgroundColor(Context.IndentLevel, bIsRowHovered);
		ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, FImGui::GetSlateColorU32(Context.TickContext, RowColor));

		ImGui::TableSetColumnIndex(0);
		DrawRowIndent(Context);
		ImRect RowRect;
		RowRect.Min.x = ImGui::GetCursorScreenPos().x;
		RowRect.Min.y = ImGui::GetCurrentTable()->RowPosY1 + 1.f;
		RowRect.Max.x = ImGui::GetCurrentWindow()->ParentWorkRect.Max.x;
		RowRect.Max.y = RowRect.Min.y + Context.RowHeight;

		if (ImGuiPropertyWidgetUtils::DrawArrayReorderButton(Context, ArrayIndex, RowRect))
		{
		}

		FImGui::OffsetCursorX(ImGui::GetStyle().IndentSpacing);
	}

	void DrawRowIndent(const FImGuiPropertyDrawContext& Context)
	{
		FImGuiTickScope TickScope{ Context.TickContext };

		static const FSlateBrush* BackgroundBrush = FAppStyle::Get().GetBrush("DetailsView.CategoryMiddle");
		static const FSlateBrush* DropShadowBrush = FAppStyle::Get().GetBrush("DetailsView.ArrayDropShadow");

		ImGui::TablePushBackgroundChannel();
		for (int32 i = 0; i < Context.IndentLevel; ++i)
		{
			FSlateColor BackgroundColor = ImGuiPropertyWidgetUtils::GetRowBackgroundColor(i, ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex());

			ImVec2 RectMin = ImGui::GetCursorScreenPos() + ImVec2(16.f * (float)i, -2.f);
			ImVec2 RectMax = RectMin + ImVec2(16.f, Context.RowHeight);

			FImGui::DrawSlateBrush(Context.TickContext, *BackgroundBrush, RectMin, RectMax, FImGui::GetSlateColorVec4(Context.TickContext, BackgroundColor));
			FImGui::DrawSlateBrush(Context.TickContext, *DropShadowBrush, RectMin, RectMax);
		}
		ImGui::TablePopBackgroundChannel();

		float RowStartX = ImGui::GetCursorPosX();
		ImGui::Dummy(ImVec2(0.f, Context.RowHeight - 5.f)); ImGui::SameLine(); // HACK: ensure row height >= 27px

		ImGui::SetCursorPosX(RowStartX + Context.IndentLevel * 16.f);
	}

	bool DrawContainerContextMenuWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		const FProperty* OwnerProperty = Context.Property->GetOwner<FProperty>();
		const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(OwnerProperty);
		const FSetProperty* SetProperty = CastField<FSetProperty>(OwnerProperty);
		const FMapProperty* MapProperty = CastField<FMapProperty>(OwnerProperty);
		const FOptionalProperty* OptionalProperty = CastField<FOptionalProperty>(OwnerProperty);
		if (!ArrayProperty && !SetProperty && !MapProperty && !OptionalProperty)
		{
			return false;
		}

		FImGui::OffsetCursorX(-ImGui::GetStyle().ItemSpacing.x * 0.5f);
		FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - DefaultRowHeight) * 0.5f) + 1.f);

		if (OptionalProperty)
		{
			const bool bIsValueSet = OptionalProperty->IsSet(Context.OwnerPropertyContainer);
			if (bIsValueSet)
			{
				auto ClearIcon = UImGuiSubsystem::Get()->RegisterOneFrameResource(IMGUI_ICON_BRUSH("ImIcon.Cross"), 16.f);
				if (FImGui::Button(Context.TickContext, "Clear", ClearIcon, FImGui::GetSimpleButtonStyle(), ImVec4(1.f, 1.f, 1.f, 1.f)))
				{
					ImGuiPropertyWidgetUtils::QueueClearOperation(Context.Object, OptionalProperty, Context.OwnerPropertyContainer);
					return true;
				}
			}
			else
			{
				FImGui::OffsetCursorX(4.f);
				FImGui::OffsetCursorY(1.f);
				if (FImGui::Button(Context.TickContext, "Set To Value", FImGui::GetSecondaryButtonStyle(), ImVec4(4.f, 1.f, 4.f, 1.f)))
				{
					ImGuiPropertyWidgetUtils::QueueInsertOperation(Context.Object, OptionalProperty, Context.OwnerPropertyContainer, 0);
					return true;
				}
			}
			return false;
		}

		auto ContextMenuIcon = UImGuiSubsystem::Get()->RegisterOneFrameResource(IMGUI_ICON_BRUSH("Icons.ChevronDown"), 16.f);
		if (FImGui::Button(Context.TickContext, "ContextMenu", ContextMenuIcon, FImGui::GetSimpleButtonStyle(), ImVec4(6.f, 1.f, 6.f, 1.f)))
		{
			ImGui::OpenPopup("ContextMenuPopup");
		}

		bool bInsert = false;
		bool bDuplicate = false;
		bool bDelete = false;
		FImGui::PushComboListViewDropdownStyle(Context.TickContext, true);
		if (ImGui::BeginPopupContextItem("ContextMenuPopup"))
		{
			FImGui::BeginComboListViewDropdownBody(Context.TickContext);
			ImGui::PushFont(nullptr, 15.f);

			auto SelectableItem = [](const char* Text)
				{
					FImGuiNamedScope LocalScope{ Text };

					float CursorPosX = ImGui::GetCursorPosX();
					bool bSelected = ImGui::Selectable("", false);

					ImGui::SameLine(); ImGui::SetCursorPosX(CursorPosX + ImGui::GetStyle().ItemSpacing.x);
					ImGui::TextUnformatted(Text);
					ImGui::SameLine(); ImGui::Dummy(ImVec2());

					return bSelected;
				};

			ImGui::Dummy(ImVec2());
			if (ArrayProperty)
			{
				bInsert = SelectableItem("    Insert    ");
				bDelete = SelectableItem("    Delete    ");
				bDuplicate = SelectableItem("    Duplicate    ");
			}
			else
			{
				bDelete = SelectableItem("    Delete    ");
			}
			ImGui::Dummy(ImVec2());

			ImGui::PopFont();
			FImGui::EndComboListViewDropdownBody(Context.TickContext);

			ImGui::EndPopup();
		}
		FImGui::PopComboListViewDropdownStyle(Context.TickContext);

		if (bInsert)
		{
			ImGuiPropertyWidgetUtils::QueueInsertOperation(Context.Object, ArrayProperty, Context.OwnerPropertyContainer, ArrayIndex);
		}
		if (bDelete)
		{
			ImGuiPropertyWidgetUtils::QueueDeleteOperation(Context.Object, OwnerProperty, Context.OwnerPropertyContainer, ArrayIndex);
		}
		if (bDuplicate)
		{
			ImGuiPropertyWidgetUtils::QueueDuplicateOperation(Context.Object, ArrayProperty, Context.OwnerPropertyContainer, ArrayIndex);
		}

		return bInsert || bDuplicate || bDelete;
	}

	bool DrawResetIcon(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		const FProperty* Property = Context.Property;
		void* PropertyContainer = Context.PropertyContainer;
		const void* PropertyContainer_CDO = Context.PropertyContainer_CDO;

		// NOTE: container always points to current ArrayIndex so reset when not a static array
		if (!IsStaticArrayProperty(Property))
		{
			ArrayIndex = 0;
		}

		bool bDrawResetIcon = false;
		if (IsStaticArrayProperty(Property) && ArrayIndex == INDEX_NONE)
		{
			// TODO: static array property requires manually checking all the elements
			for (int32 ElementIndex = 0; ElementIndex < Property->ArrayDim; ++ElementIndex)
			{
				if (!IsPropertyIdentical(Property, PropertyContainer, PropertyContainer_CDO, ElementIndex))
				{
					bDrawResetIcon = true;
					break;
				}
			}
		}
		else
		{
			bDrawResetIcon = !IsPropertyIdentical(Property, PropertyContainer, PropertyContainer_CDO, ArrayIndex);
		}

		if (!bDrawResetIcon)
		{
			return false;
		}

		FImGuiTickScope TickScope{ Context.TickContext };

		FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - DefaultRowHeight) * 0.5f) + 2.f);
		FImGui::OffsetCursorX(ImGui::GetColumnWidth() - 20.f);

		auto ResetIcon = UImGuiSubsystem::Get()->RegisterOneFrameResource(IMGUI_ICON_BRUSH("PropertyWindow.DiffersFromDefault"), 16.f);
		bool bReset = FImGui::Button(Context.TickContext, "Reset", ResetIcon, FImGui::GetHoverOnlyButtonStyle(), ImVec4(1.f, 1.f, 1.f, 1.f));

		// check if we can reset the property before starting transaction
		if (bReset && !CanResetProperty(Property, PropertyContainer, PropertyContainer_CDO, Context.OwnerPropertyContainer, ArrayIndex))
		{
			bReset = false;
			ImGuiPropertyWidgetUtils::ShowError_FailedReset_DuplicateEntry(IsSetProperty(Property->GetOwner<FProperty>()));
		}

		if (bReset)
		{
			ImGuiPropertyWidgetUtils::QueuePropertyResetOperation(Context.Object, Property, PropertyContainer, PropertyContainer_CDO, ArrayIndex);
		}

		return bReset;
	}

	bool DrawCollapsingHeaderRow(const FImGuiPropertyDrawContext& Context, const char* Label, const FSlateColor& RowColor, const FSlateColor& RowColorHovered, uint32 TextColor)
	{
		FImGuiTickScope TickScope{ Context.TickContext };

		FImGuiScopedRevertDisabledState RevertDisabledState{};

		FImGuiScopedStyleEdit Style
		{
			ImGuiCol_Text, TextColor
		};

		ImGui::TableNextRow();
		const bool bIsRowHovered = ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex();

		ImGui::TableSetColumnIndex(0);

		auto OffsetX = FImGui::TableBeginContentSpanningAllColumns();

		DrawRowIndent(Context);

		ImRect Rect;
		Rect.Min = ImVec2(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y - 2.f);
		Rect.Max = ImVec2(ImGui::GetCurrentTable()->BgClipRect.Max.x, Rect.Min.y + DefaultRowHeight);
		ImGui::GetWindowDrawList()->AddRectFilled(Rect.Min, Rect.Max, FImGui::GetSlateColorU32(Context.TickContext, bIsRowHovered ? RowColor : RowColorHovered));

		bool bOpen = ImGui::CollapsingHeader(Label, ImGuiTreeNodeFlags_SpanAvailWidth);

		FImGui::TableEndContentSpanningAllColumns(OffsetX);

		return bOpen;
	}

	void DrawRow(FImGuiPropertyDrawContext Context, int32 ArrayIndex)
	{
		using namespace ImGuiPropertyWidgetUtils;

		FImGuiTickScope TickScope{ Context.TickContext };

		const FProperty* Property = Context.Property;

		bool bIsMapKeyProp = Property->GetOwner<FMapProperty>() != nullptr && ArrayIndex != INDEX_NONE;

		if (IsStaticArrayProperty(Property) && ArrayIndex == INDEX_NONE)
		{
			FPropertyScope PropertyScope{ Property, INDEX_NONE };

			if (DrawPropertyHeaderRow(Context, ArrayIndex))
			{
				Context.IndentLevel += 1;
				Context.RowHeight = GetDesiredRowHeight(Property);

				for (int32 ElementIndex = 0; ElementIndex < Property->ArrayDim; ++ElementIndex)
				{
					FImGuiNamedScope ElementScope{ ElementIndex };
					DrawRow(Context, ElementIndex);
				}
			}
		}
		else if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
		{
			FPropertyScope PropertyScope{ Property, INDEX_NONE };

			void* ArrayContainer = ArrayProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer);
			const void* ArrayContainer_CDO = Context.PropertyContainer_CDO ? ArrayProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO) : nullptr;
			FScriptArrayHelper ArrayHelper(ArrayProperty, ArrayContainer);
			FScriptArrayHelper ArrayHelper_CDO(ArrayProperty, ArrayContainer_CDO);
			if (ArrayHelper.Num() == 0)
			{
				DrawPropertyHeader_EmptyContainer(Context, FContainerHelperArg(TInPlaceType<FScriptArrayHelper>(), ArrayHelper));
			}
			else if (DrawPropertyHeaderRow(Context, ArrayIndex))
			{
				FImGuiPropertyDrawContext ElementPropContext = Context;
				ElementPropContext.SetInnerProperty(ArrayProperty->Inner, nullptr, nullptr, ArrayContainer);

				const void* ElementDefaultValue = GetPropertyDefaultValue(ArrayProperty->Inner);

				for (int32 ElementIndex = 0; ElementIndex < ArrayHelper.Num(); ++ElementIndex)
				{
					FImGuiNamedScope ElementScope{ ElementIndex };

					ElementPropContext.PropertyContainer = ArrayHelper.GetElementPtr(ElementIndex);
					ElementPropContext.PropertyContainer_CDO = !ArrayHelper_CDO.IsValidIndex(ElementIndex) ? ElementDefaultValue : ArrayHelper_CDO.GetElementPtr(ElementIndex);
					DrawRow(ElementPropContext, ElementIndex);
				}
			}
		}
		else if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
		{
			FPropertyScope PropertyScope{ Property, INDEX_NONE };

			void* SetContainer = SetProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer);
			const void* SetContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : SetProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO);
			FScriptSetHelper SetHelper(SetProperty, SetContainer);
			FScriptSetHelper SetHelper_CDO(SetProperty, SetContainer_CDO);
			if (SetHelper.Num() == 0)
			{
				DrawPropertyHeader_EmptyContainer(Context, FContainerHelperArg(TInPlaceType<FScriptSetHelper>(), SetHelper));
			}
			else if (DrawPropertyHeaderRow(Context, ArrayIndex))
			{
				FImGuiPropertyDrawContext ElementPropContext = Context;
				ElementPropContext.SetInnerProperty(SetProperty->ElementProp, nullptr, nullptr, SetContainer);

				const void* ElementDefaultValue = GetPropertyDefaultValue(SetProperty->ElementProp);

				for (int32 ElementIndex = 0; ElementIndex < SetHelper.GetMaxIndex(); ++ElementIndex)
				{
					if (!SetHelper.IsValidIndex(ElementIndex))
					{
						continue;
					}

					FImGuiNamedScope ElementScope{ ElementIndex };

					ElementPropContext.PropertyContainer = SetHelper.GetElementPtr(ElementIndex);
					ElementPropContext.PropertyContainer_CDO = !SetHelper_CDO.IsValidIndex(ElementIndex) ? ElementDefaultValue : SetHelper_CDO.GetElementPtr(ElementIndex);
					DrawRow(ElementPropContext, ElementIndex);
				}
			}
		}
		else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			FPropertyScope PropertyScope{ Property, INDEX_NONE };

			void* MapContainer = MapProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer);
			const void* MapContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : MapProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO);
			FScriptMapHelper MapHelper(MapProperty, MapContainer);
			FScriptMapHelper MapHelper_CDO(MapProperty, MapContainer_CDO);
			if (MapHelper.Num() == 0)
			{
				DrawPropertyHeader_EmptyContainer(Context, FContainerHelperArg(TInPlaceType<FScriptMapHelper>(), MapHelper));
			}
			else if (DrawPropertyHeaderRow(Context, ArrayIndex))
			{
				FImGuiPropertyDrawContext ElementPropContext = Context;
				ElementPropContext.SetInnerProperty(MapProperty->KeyProp, nullptr, nullptr, MapContainer);
				ElementPropContext.RowHeight = DefaultRowHeight;

				for (int32 ElementIndex = 0; ElementIndex < MapHelper.GetMaxIndex(); ++ElementIndex)
				{
					if (!MapHelper.IsValidIndex(ElementIndex))
					{
						continue;
					}

					FImGuiNamedScope ElementScope{ ElementIndex };

					ElementPropContext.PropertyContainer = MapHelper.GetPairPtr(ElementIndex);
					ElementPropContext.PropertyContainer_CDO = !MapHelper_CDO.IsValidIndex(ElementIndex) ? nullptr : MapHelper_CDO.GetPairPtr(ElementIndex);
					DrawRow(ElementPropContext, ElementIndex);
				}
			}
		}
		else if (const FOptionalProperty* OptionalProperty = CastField<FOptionalProperty>(Property))
		{
			FPropertyScope PropertyScope{ Property, INDEX_NONE };

			check(ArrayIndex == INDEX_NONE);
			DrawPropertyRow_Optional(Context);
		}
		else if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
			StructProperty && !IsSoftObjectPathProperty(Property) && !IsSoftClassPathProperty(Property) && !bIsMapKeyProp)
		{
			FPropertyScope PropertyScope{ Property, ArrayIndex };

			FImGuiPropertyDrawContext SructPropContext = Context;
			SructPropContext.RowHeight = GetDesiredRowHeight(Property);
			DrawStructProperty(SructPropContext, ArrayIndex);
		}
		else if (Property->IsA<FObjectPropertyBase>() && IsInstancedProperty(Property) && !bIsMapKeyProp)
		{
			FPropertyScope PropertyScope{ Property, ArrayIndex };

			FImGuiPropertyDrawContext ObjectPropContext = Context;
			ObjectPropContext.RowHeight = GetDesiredRowHeight(Property);
			DrawObjectProperty(ObjectPropContext, ArrayIndex);
		}
		else
		{
			if (const FMapProperty* OwnerMapProperty = Property->GetOwner<FMapProperty>(); OwnerMapProperty && ArrayIndex != INDEX_NONE)
			{
				DrawPropertyRow_Map(Context, ArrayIndex);
			}
			else
			{
				FPropertyScope PropertyScope{ Property, ArrayIndex };
				Context.RowHeight = GetDesiredRowHeight(Property);
				DrawPropertyWidgetRow(Context, ArrayIndex);
			}
		}
	}

	bool DrawPropertyHeaderRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		using namespace ImGuiPropertyWidgetUtils;

		const FProperty* Property = Context.Property;

		FImGuiPropertyTypeCustomization* PropertyCustomization = nullptr;
		const FStructProperty* StructProperty = nullptr;
		const FObjectPropertyBase* ObjectProperty = nullptr;
		{
			if (IsStaticArrayProperty(Property))
			{
				if (ArrayIndex != INDEX_NONE)
				{
					StructProperty = CastField<FStructProperty>(Property);
					ObjectProperty = IsInstancedProperty(Property) ? CastField<FObjectPropertyBase>(Property) : nullptr;
				}
			}
			else
			{
				StructProperty = CastField<FStructProperty>(Property);
				ObjectProperty = IsInstancedProperty(Property) ? CastField<FObjectPropertyBase>(Property) : nullptr;
			}

			FName PropertyNameForCustomization = NAME_None;
			if (StructProperty)
			{
				PropertyNameForCustomization = StructProperty->Struct->GetFName();
			}
			else if (ObjectProperty)
			{
				UObject* Object = ObjectProperty->GetObjectPropertyValue_InContainer(Context.PropertyContainer, IsStaticArrayProperty(ObjectProperty) ? ArrayIndex : 0);
				PropertyNameForCustomization = Object ? Object->GetClass()->GetFName() : ObjectProperty->PropertyClass->GetFName();
			}
			PropertyCustomization = ImGuiPropertyWidgetUtils::PropertyTypeCustomizations.Find(PropertyNameForCustomization);
		}

		bool bShowChildProperties = false;
		{
			FImGuiScopedRevertDisabledState RevertDisabledState{};

			if (PropertyCustomization && PropertyCustomization->CustomHeaderContentFunc)
			{
				bShowChildProperties = PropertyCustomization->CustomHeaderContentFunc(Context, ArrayIndex, false);
				// NOTE: no need for `ImGui::SameLine()` as this is the last element in this column
			}
			else
			{
				bShowChildProperties = BeginPropertyHeaderRow(Context, ArrayIndex);

				ImGui::BeginGroup();
				FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));
				FImGui::TextBlock(GetDefaultPropertyLabel(Property, ArrayIndex));
				ImGui::EndGroup();
			}
		}

		ImGui::TableSetColumnIndex(1);
		{
			FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);

			if (IsStaticArrayProperty(Property) && ArrayIndex == INDEX_NONE)
			{
				FImGui::TextBlockf("%i Array elements", Property->ArrayDim);
			}
			else if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
			{
				FScriptArrayHelper ArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer));
				if (DrawContainerHeaderWidget(Context, FContainerHelperArg(TInPlaceType<FScriptArrayHelper>(), ArrayHelper)))
				{

				}
			}
			else if (const FSetProperty* SetProperty = CastField<FSetProperty>(Property))
			{
				FScriptSetHelper SetHelper(SetProperty, SetProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer));
				if (DrawContainerHeaderWidget(Context, FContainerHelperArg(TInPlaceType<FScriptSetHelper>(), SetHelper)))
				{
				}
			}
			else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
			{
				FScriptMapHelper MapHelper(MapProperty, MapProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer));
				if (DrawContainerHeaderWidget(Context, FContainerHelperArg(TInPlaceType<FScriptMapHelper>(), MapHelper)))
				{
				}
			}
			else if (StructProperty)
			{
				if (PropertyCustomization && PropertyCustomization->CustomValueContentFunc)
				{
					const float AvailableContentWidth = ImGui::GetColumnWidth() - (ArrayIndex != INDEX_NONE ? GetContainerContextMenuButtonWidth(Property) : 0.f);
					PropertyCustomization->CustomValueContentFunc(Context, ArrayIndex, AvailableContentWidth);
				}
				else
				{
					ImGui::BeginGroup();
					FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - DefaultRowHeight) * 0.5f));

					int32 MemberCount = 0;
					for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
					{
						MemberCount++;
					}
					FImGui::TextBlockf(MemberCount > 1 ? "%i members" : "%i member", MemberCount);

					ImGui::EndGroup();
				}

				ImGui::SameLine();

				if (DrawContainerContextMenuWidget(Context, ArrayIndex))
				{
				}
			}
			else if (ObjectProperty)
			{
				ImGui::BeginGroup();
				FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - DefaultRowHeight) * 0.5f));
				const float AvailableContentWidth = ImGui::GetColumnWidth() - (ArrayIndex != INDEX_NONE ? GetContainerContextMenuButtonWidth(Property) : 0.f);
				DrawPropertyWidget(Context, IsStaticArrayProperty(Property) ? ArrayIndex : INDEX_NONE, AvailableContentWidth);
				ImGui::EndGroup();

				ImGui::SameLine();

				if (DrawContainerContextMenuWidget(Context, ArrayIndex))
				{
				}
			}
		}

		ImGui::TableSetColumnIndex(2);
		{
			if (DrawResetIcon(Context, ArrayIndex))
			{
			}
		}

		return bShowChildProperties;
	}

	void DrawPropertyWidgetRow(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
	{
		// TODO: better clipping support
		if (ImGuiPropertyWidgetUtils::AddInvisibleRow(Context.RowHeight))
		{
			return;
		}

		BeginPropertyWidgetRow(Context, ArrayIndex);

		const FProperty* Property = Context.Property;

		{
			FImGuiScopedRevertDisabledState RevertDisabledState{};

			FImGui::TextBlock(GetDefaultPropertyLabel(Property, ArrayIndex));
		}

		ImGui::TableSetColumnIndex(1);
		{
			FImGui::OffsetCursorX(ImGui::GetStyle().ItemSpacing.x);

			const float AvailableContentWidth = ImGui::GetColumnWidth() - (ArrayIndex != INDEX_NONE ? GetContainerContextMenuButtonWidth(Property) : 0.f);
			DrawPropertyWidget(Context, IsStaticArrayProperty(Property) ? ArrayIndex : INDEX_NONE, AvailableContentWidth);

			ImGui::SameLine();

			if (DrawContainerContextMenuWidget(Context, ArrayIndex))
			{
			}
		}

		ImGui::TableSetColumnIndex(2);
		{
			if (DrawResetIcon(Context, ArrayIndex))
			{
			}
		}
	}

	FORCEINLINE static void SetNextWidgetSize(float ExpectedWidth, float ContentRegionAvailWidth, float MinDesiredWidth = 128.f)
	{
		if ((ImGui::GetCurrentContext()->NextItemData.HasFlags & ImGuiNextItemDataFlags_HasWidth) > 0)
		{
			return;
		}

		ImGui::SetNextItemWidth(FMath::Clamp(ContentRegionAvailWidth, 32.f, FMath::Max(ExpectedWidth, MinDesiredWidth)));
	}

	template <typename T> struct TCppToFProperty;
	template<> struct TCppToFProperty<uint8>  { using Type = FByteProperty; };
	template<> struct TCppToFProperty<uint16> { using Type = FUInt16Property; };
	template<> struct TCppToFProperty<uint32> { using Type = FUInt32Property; };
	template<> struct TCppToFProperty<uint64> { using Type = FUInt64Property; };
	template<> struct TCppToFProperty<int8>	  { using Type = FInt8Property; };
	template<> struct TCppToFProperty<int16>  { using Type = FInt16Property; };
	template<> struct TCppToFProperty<int32>  { using Type = FIntProperty; };
	template<> struct TCppToFProperty<int64>  { using Type = FInt64Property; };
	template<> struct TCppToFProperty<float>  { using Type = FFloatProperty; };
	template<> struct TCppToFProperty<double> { using Type = FDoubleProperty; };

	template <typename T>
	struct FNumericWidgetScratchData
	{
		T Value;
		T StepSize = 1;
		T MinValue = 0;
		T MaxValue = 0;
	};

	template <typename T>
	static bool DrawNumericWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool& bModified, float ContentRegionAvailWidth)
	{
		using TPropertyType = TCppToFProperty<T>::Type;
		const TPropertyType* NumericProperty = CastField<TPropertyType>(Context.Property);
		if (!NumericProperty)
		{
			return false;
		}

		T PropertyValue;
		T StepSize = 1;
		T MinValue = 0;
		T MaxValue = 0;

		FImGuiPropertyWidget* Widget = Context.Widget;

		const FImGuiPropertyWidget::FScratchDataKey ScratchDataKey{ Context.Property, Context.PropertyContainer, ArrayIndex };
		FNumericWidgetScratchData<T>* ScratchData = Widget->GetScratchData<FNumericWidgetScratchData<T>>(ScratchDataKey);
		if (ScratchData)
		{
			PropertyValue = ScratchData->Value;
			StepSize = ScratchData->StepSize;
			MinValue = ScratchData->MinValue;
			MaxValue = ScratchData->MaxValue;
		}
		else
		{
			PropertyValue = NumericProperty->GetPropertyValue_InContainer(Context.PropertyContainer, ArrayIndex);
#if WITH_METADATA
			const FString& ClampMinString = NumericProperty->GetMetaData(IMGUI_FNAME("ClampMin"));
			if (!ClampMinString.IsEmpty())
			{
				TTypeFromString<T>::FromString(MinValue, *ClampMinString);
			}

			const FString& ClampMaxString = NumericProperty->GetMetaData(IMGUI_FNAME("ClampMax"));
			if (!ClampMaxString.IsEmpty())
			{
				TTypeFromString<T>::FromString(MaxValue, *ClampMaxString);
			}
#endif
		}

		// TODO: switch to `SetNextWidgetSize` but not sure how to calculate item width here atm
		if ((ImGui::GetCurrentContext()->NextItemData.HasFlags & ImGuiNextItemDataFlags_HasWidth) == 0)
		{
			ImGui::SetNextItemWidth(FMath::Clamp(ContentRegionAvailWidth, 32.f, 128.f));
		}

		ImGui::PushStyleVarY(ImGuiStyleVar_FramePadding, 2.f);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.f);
		ImGui::PushStyleColor(ImGuiCol_Text, 0xffffffff);
		bool bChanged = FImGui::SpinBox("##Numeric", PropertyValue, FImGui::GetSpinBoxStyle(), StepSize, MinValue, MaxValue);
		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor();

		// TODO: this should be `ImGui::IsItemActivated` but due to how activation works for SpinBox widget it fires deactivation when clicked
		// This is probably the same issue when using "IO.ConfigDragClickToInputText=true" with DragScalar
		if (ImGui::IsItemActive() && !ScratchData)
		{
			auto WidgetData = Widget->AllocateScratchData<FNumericWidgetScratchData<T>>(ScratchDataKey);
			WidgetData->Value = PropertyValue;
			WidgetData->StepSize = StepSize;
			WidgetData->MinValue = MinValue;
			WidgetData->MaxValue = MaxValue;
		}
		else if (ScratchData)
		{
			ScratchData->Value = PropertyValue;
		}

		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			bModified = true;
			Widget->ReleaseScratchData(ScratchDataKey);
		}
		else if (ImGui::IsItemDeactivated())
		{
			// TODO: We should not have to compare value here but due to how spinbox handles increments (using mouse scroll) it doesn't fire deactivate+modified correctly
			// We do not receive `IsItemDeactivatedAfterEdit` in this case :(
			T OriginalValue = NumericProperty->GetPropertyValue_InContainer(Context.PropertyContainer, ArrayIndex);
			if (ScratchData && ScratchData->Value != OriginalValue)
			{
				bModified = true;
			}
			Widget->ReleaseScratchData(ScratchDataKey);
		}

		if (bModified)
		{
			bModified = TrySetPropertyValue(Context, ArrayIndex, NumericProperty, PropertyValue);
		}

		return true;
	}

	struct FStringWidgetScratchData
	{
		TArray<char> StringBuffer;

		static void CleanupFunc(void* Ptr)
		{
			FStringWidgetScratchData* ScratchData = (FStringWidgetScratchData*)Ptr;
			ScratchData->~FStringWidgetScratchData();
		}

		static int32 TextInputCallback(ImGuiInputTextCallbackData* CallbackData)
		{
			if (CallbackData->EventFlag == ImGuiInputTextFlags_CallbackResize)
			{
				FStringWidgetScratchData* ScratchData = (FStringWidgetScratchData*)CallbackData->UserData;
				ScratchData->StringBuffer.SetNumZeroed(CallbackData->BufSize);

				CallbackData->Buf = ScratchData->StringBuffer.GetData();
				CallbackData->BufSize = ScratchData->StringBuffer.Num();
			}
			return 0;
		}
	};

	static const char* DrawStringWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, const FString& Value, float ContentRegionAvailWidth)
	{
		// shared for widgets not currently being modified
		static FStringWidgetScratchData InactiveStateScratchData;

		FImGuiPropertyWidget* Widget = Context.Widget;

		const FImGuiPropertyWidget::FScratchDataKey ScratchDataKey{Context.Property, Context.PropertyContainer, ArrayIndex };
		FStringWidgetScratchData* ScratchData = Widget->GetScratchData<FStringWidgetScratchData>(ScratchDataKey);
		if (!ScratchData)
		{
			ScratchData = &InactiveStateScratchData;

			FAnsiString ValueANSI = FAnsiString(*Value);
			if ((ValueANSI.Len() + 1) > ScratchData->StringBuffer.Num())
			{
				ScratchData->StringBuffer.SetNumZeroed((ValueANSI.Len() + 1) * 2);
			}
			FMemory::Memcpy(ScratchData->StringBuffer.GetData(), *ValueANSI, ValueANSI.Len() + 1);
		}

		SetNextWidgetSize(ImGui::CalcTextSize(ScratchData->StringBuffer.GetData()).x + 30.f, ContentRegionAvailWidth);

		ImGui::PushStyleVarY(ImGuiStyleVar_FramePadding, 4.5f);
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.f);
		ImGui::PushStyleColor(ImGuiCol_Text, 0xffffffff);
		FImGui::EditableTextBox("##String", nullptr, ScratchData->StringBuffer.GetData(), ScratchData->StringBuffer.NumBytes(), ImGuiInputTextFlags_CallbackResize, &FStringWidgetScratchData::TextInputCallback, ScratchData);
		ImGui::PopStyleVar(2);
		ImGui::PopStyleColor();

		if (ImGui::IsItemActivated())
		{
			auto WidgetData = Widget->AllocateScratchData<FStringWidgetScratchData>(ScratchDataKey, *ScratchData, &FStringWidgetScratchData::CleanupFunc);
			ensureAlways(WidgetData);
		}

		if (ImGui::IsItemDeactivatedAfterEdit())
		{
			Widget->ReleaseScratchData(ScratchDataKey);
			return ScratchData->StringBuffer.GetData();
		}
		else if (ImGui::IsItemDeactivated())
		{
			Widget->ReleaseScratchData(ScratchDataKey);
		}

		return nullptr;
	}

	static bool DrawEnumWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool& bModified, float ContentRegionAvailWidth)
	{
		const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Context.Property);
		const FByteProperty* ByteProperty = CastField<FByteProperty>(Context.Property);

		int32 SelectedIndex = INDEX_NONE;
		const UEnum* EnumClass = nullptr;
		if (EnumProperty)
		{
			EnumClass = EnumProperty->GetEnum();

			void* ValuePtr = EnumProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ArrayIndex);
			SelectedIndex = EnumProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(ValuePtr);
		}
		else if (ByteProperty)
		{
			EnumClass = ByteProperty->GetIntPropertyEnum();

			void* ValuePtr = ByteProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ArrayIndex);
			SelectedIndex = ByteProperty->GetPropertyValue(ValuePtr);
		}

		if (!EnumClass)
		{
			return false;
		}

		const char* DisplayText = ImGuiPropertyWidgetUtils::GetEnumDisplayText(EnumClass, SelectedIndex);
		SetNextWidgetSize((DisplayText ? ImGui::CalcTextSize(DisplayText).x : 0.f) + 40.f, ContentRegionAvailWidth);

		bModified = ImGuiPropertyWidgetUtils::EnumWidget(Context.TickContext, EnumClass, SelectedIndex);
		if (bModified)
		{
			if (EnumProperty)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, &SelectedIndex);
			}
			else if (ByteProperty)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, &SelectedIndex);
			}
		}

		return true;
	}

#if WITH_METADATA
	struct FComboOptionsWidgetScratchData
	{
		TArray<FAnsiString> Options;

		void PopuplateOptions(TNonNullPtr<const FProperty> Property, TNonNullPtr<UObject> Object, const FName& MetaDataKey)
		{
			Options.Reset();

			FString GetOptionsFunctionName = Property->GetOwnerProperty()->GetMetaData(MetaDataKey);
			if (!GetOptionsFunctionName.IsEmpty())
			{
				TArray<FString> StrOptions;
				TArray<FName> NameOptions;
				if (PropertyPathHelpers::GetPropertyValue(Object, GetOptionsFunctionName, StrOptions))
				{
					Algo::Transform(StrOptions, Options, [](const FString& InOption) { return FAnsiString(*InOption); });
				}
				else if (PropertyPathHelpers::GetPropertyValue(Object, GetOptionsFunctionName, NameOptions))
				{
					Algo::Transform(NameOptions, Options, [](const FName& InOption) { return FAnsiString(*InOption.ToString()); });
				}
			}
		}

		static void CleanupFunc(void* Ptr)
		{
			FComboOptionsWidgetScratchData* ScratchData = (FComboOptionsWidgetScratchData*)Ptr;
			ScratchData->~FComboOptionsWidgetScratchData();
		}
	};

	static bool DrawComboOptionsWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool& bModified, float ContentRegionAvailWidth)
	{
		FName MetaDataKey = GetPropertyOptionsMetaDataKey(Context.Property);
		if (MetaDataKey.IsNone())
		{
			return false;
		}

		const FStrProperty* StrProperty = CastField<FStrProperty>(Context.Property);
		const FNameProperty* NameProperty = CastField<FNameProperty>(Context.Property);
		if (!StrProperty && !NameProperty)
		{
			return false;
		}

		FString CurrentValue;
		if (StrProperty)
		{
			CurrentValue = StrProperty->GetPropertyValue_InContainer(Context.PropertyContainer, ArrayIndex);
		}
		else if (NameProperty)
		{
			CurrentValue = NameProperty->GetPropertyValue_InContainer(Context.PropertyContainer, ArrayIndex).ToString();
		}

		// actual widget logic
		{
			const FAnsiString PreviewText = FAnsiString(*CurrentValue);
			FImGuiTickContext* TickContext = Context.TickContext;
			const FImGuiPropertyWidget::FScratchDataKey ScratchDataKey{ Context.Property, Context.PropertyContainer, ArrayIndex };
			FComboOptionsWidgetScratchData* ScratchData = nullptr;

			SetNextWidgetSize(ImGui::CalcTextSize(*PreviewText).x + 40.f, ContentRegionAvailWidth);

			FImGui::PushComboListViewDropdownStyle(TickContext, /*bNormalDropdown=*/false);
			bool bPopupOpen = FImGui::BeginCombo(TickContext, "##ComboBox", *PreviewText, FImGui::GetComboButtonStyle());
			if (bPopupOpen)
			{
				if (ImGui::IsWindowAppearing())
				{
					ScratchData = Context.Widget->AllocateScratchData<FComboOptionsWidgetScratchData>(ScratchDataKey, FComboOptionsWidgetScratchData{}, &FComboOptionsWidgetScratchData::CleanupFunc);
					ScratchData->PopuplateOptions(Context.Property, Context.Object, MetaDataKey);
				}
				else
				{
					ScratchData = Context.Widget->GetScratchData<FComboOptionsWidgetScratchData>(ScratchDataKey);
				}

				FImGui::BeginComboListViewDropdownBody(TickContext);

				auto ComboListSelectable = [](bool bWasSelected, const char* Text)
					{
						// TODO: ideally would prefer Selectable with custom text padding but that does not exist
						// need something like SelectableTextAlign but using absolute unit otherwise list can misalign
						float CursorPosX = ImGui::GetCursorPosX();
						bool bSelected = ImGui::Selectable("", bWasSelected);

						if (ImGui::IsWindowAppearing() && bWasSelected)
						{
							ImGui::ScrollToItem();
							ImGui::SetItemDefaultFocus();
						}

						ImGui::SameLine(); ImGui::SetCursorPosX(CursorPosX + ImGui::GetStyle().ItemSpacing.x);
						ImGui::TextUnformatted(Text);
						ImGui::SameLine(); ImGui::Dummy(ImVec2());

						return bSelected;
					};

				if (ScratchData && !ScratchData->Options.IsEmpty())
				{
					for (int32 OptionIndex = 0; OptionIndex < ScratchData->Options.Num(); ++OptionIndex)
					{
						FImGuiNamedScope Scope{ OptionIndex };

						if (ComboListSelectable(PreviewText.Equals(ScratchData->Options[OptionIndex]), *ScratchData->Options[OptionIndex]))
						{
							bModified = true;
							CurrentValue = FString(*ScratchData->Options[OptionIndex]);
						}
					}
				}
				else
				{
					FImGuiNamedScope Scope{ INDEX_NONE };

					ImGui::BeginDisabled();
					ComboListSelectable(false, "GetOptions() returned no results");
					ImGui::EndDisabled();
				}

				FImGui::EndComboListViewDropdownBody(TickContext);
				ImGui::EndCombo();
			}
			FImGui::PopComboListViewDropdownStyle(TickContext);

			if (ScratchData && !bPopupOpen)
			{
				Context.Widget->ReleaseScratchData(ScratchDataKey);
			}

			if (PreviewText.Len() > 0)
			{
				FImGui::SetItemTooltip(*PreviewText);
			}
		}

		if (bModified)
		{
			if (StrProperty)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, StrProperty, CurrentValue);
			}
			else if (NameProperty)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, NameProperty, FName(CurrentValue));
			}
		}

		return true;
	}
#endif //#if WITH_METADATA

	// TODO: these should be pooled or stored inside property widget
	TMap<uint32, FImGuiClassPicker> ClassPickers;
	TMap<uint32, FImGuiAssetPicker> AssetPickers;
	static bool DrawAssetPicker(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool& bModified, float ContentRegionAvailWidth)
	{
		DECLARE_SCOPE_CYCLE_COUNTER(TEXT("PropertyWidget::DrawAssetPicker"), STAT_ImGuiDrawAssetPicker, STATGROUP_ImGui);

		if (!IsAssetProperty(Context.Property))
		{
			return false;
		}

		FSoftObjectPtr CurrentAsset{};
		const UClass* AssetClass = nullptr;

		const FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Context.Property);
		const FSoftObjectProperty* SoftObjectProperty = CastField<FSoftObjectProperty>(Context.Property);
		const FWeakObjectProperty* WeakObjectProperty = CastField<FWeakObjectProperty>(Context.Property);
		if (ObjectProperty)
		{
			AssetClass = ObjectProperty->PropertyClass.Get();
			CurrentAsset = *ObjectProperty->GetPropertyValuePtr_InContainer(Context.PropertyContainer, ArrayIndex);
		}
		else if (SoftObjectProperty)
		{
			AssetClass = SoftObjectProperty->PropertyClass.Get();
			CurrentAsset = *SoftObjectProperty->GetPropertyValuePtr_InContainer(Context.PropertyContainer, ArrayIndex);
		}
		else if (WeakObjectProperty)
		{
			AssetClass = WeakObjectProperty->PropertyClass.Get();
			CurrentAsset = *WeakObjectProperty->GetPropertyValuePtr_InContainer(Context.PropertyContainer, ArrayIndex);
		}
		else if (IsSoftObjectPathProperty(Context.Property))
		{
			AssetClass = UObject::StaticClass();

			FSoftObjectPath SoftObjectPath;
			Context.Property->GetSingleValue_InContainer(Context.PropertyContainer, &SoftObjectPath, ArrayIndex);
			CurrentAsset = SoftObjectPath;
		}

		if (!AssetClass)
		{
			return false;
		}

		uint32 Key = HashCombine(ArrayIndex, HashCombine(GetTypeHash(Context.Property), GetTypeHash(Context.PropertyContainer)));
		auto* AssetPicker = AssetPickers.Find(Key);
		if (!AssetPicker)
		{
			AssetPicker = &AssetPickers.Add(Key, FImGuiAssetPicker::MakeWidget(AssetClass));

#if WITH_METADATA
			const FProperty* PropertyForMetadata = Context.Property;
			if (const FArrayProperty* OwnerArrayProperty = PropertyForMetadata->GetOwner<FArrayProperty>())
			{
				PropertyForMetadata = OwnerArrayProperty;
			}
			else if (const FSetProperty* OwnerSetProperty = PropertyForMetadata->GetOwner<FSetProperty>())
			{
				PropertyForMetadata = OwnerSetProperty;
			}
			else if (const FMapProperty* OwnerMapProperty = PropertyForMetadata->GetOwner<FMapProperty>())
			{
				PropertyForMetadata = OwnerMapProperty;
			}

			TArray<const UClass*> AllowedClasses = GetClassesFromMetadataString(PropertyForMetadata->GetMetaData(IMGUI_FNAME("AllowedClasses")));
			for (const UClass* Class : AllowedClasses)
			{
				AssetPicker->EnableFilter(FImGuiAllowedClassFilter(Class));
			}

			TArray<const UClass*> DisallowedClasses = GetClassesFromMetadataString(PropertyForMetadata->GetMetaData(IMGUI_FNAME("DisallowedClasses")));
			for (const UClass* Class : DisallowedClasses)
			{
				AssetPicker->EnableFilter(FImGuiDisallowedClassFilter(Class));
			}
#endif
		}

		if ((ImGui::GetCurrentContext()->NextItemData.HasFlags & ImGuiNextItemDataFlags_HasWidth) == 0)
		{
			ImGui::SetNextItemWidth(FMath::Clamp(ContentRegionAvailWidth, 100.f, 300.f));
		}
		bModified = AssetPicker->Draw(Context.TickContext, "##Asset", CurrentAsset, EImGuiAssetPickerFlags::None);
		if (bModified)
		{
			if (ObjectProperty)
			{
				TObjectPtr<UObject> NewValue = CurrentAsset.LoadSynchronous();
				bModified = TrySetPropertyValue(Context, ArrayIndex, ObjectProperty, NewValue);
			}
			else if (SoftObjectProperty)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, SoftObjectProperty, CurrentAsset);
			}
			else if (WeakObjectProperty)
			{
				FWeakObjectPtr NewValue = CurrentAsset.LoadSynchronous();
				bModified = TrySetPropertyValue(Context, ArrayIndex, WeakObjectProperty, NewValue);
			}
			else if (IsSoftObjectPathProperty(Context.Property))
			{
				FSoftObjectPath NewValue = CurrentAsset.ToSoftObjectPath();
				bModified = TrySetPropertyValue(Context, ArrayIndex, &NewValue);
			}
			else
				checkNoEntry();
		}

		return true;
	}

	static bool DrawClassPicker(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, bool& bModified, float ContentRegionAvailWidth)
	{
		DECLARE_SCOPE_CYCLE_COUNTER(TEXT("PropertyWidget::DrawClassPicker"), STAT_ImGuiDrawClassPicker, STATGROUP_ImGui);

		FSoftObjectPtr CurrentAsset{};
		const UClass* AssetClass = nullptr;

		const FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Context.Property);
		const FClassProperty* ClassProperty = CastField<FClassProperty>(Context.Property);
		const FSoftClassProperty* SoftClassProperty = CastField<FSoftClassProperty>(Context.Property);
		const bool bIsSoftClassPathProperty = IsSoftClassPathProperty(Context.Property);
		const bool bIsInstancedObjectProperty = ObjectProperty && IsInstancedProperty(Context.Property);
		if (ClassProperty)
		{
			CurrentAsset = Cast<UClass>(*ClassProperty->GetPropertyValuePtr_InContainer(Context.PropertyContainer, ArrayIndex));
			AssetClass = ClassProperty->MetaClass.Get();
		}
		else if (SoftClassProperty)
		{
			CurrentAsset = *SoftClassProperty->GetPropertyValuePtr_InContainer(Context.PropertyContainer, ArrayIndex);
			AssetClass = SoftClassProperty->MetaClass.Get();
		}
		else if (bIsSoftClassPathProperty)
		{
			AssetClass = UObject::StaticClass();

			FSoftClassPath SoftClassPath;
			Context.Property->GetSingleValue_InContainer(Context.PropertyContainer, &SoftClassPath, ArrayIndex);
			CurrentAsset = SoftClassPath;
		}
		else if (bIsInstancedObjectProperty)
		{
			AssetClass = ObjectProperty->PropertyClass.Get();
			TObjectPtr<UObject> CurrentObject = *ObjectProperty->GetPropertyValuePtr_InContainer(Context.PropertyContainer, ArrayIndex);
			if (CurrentObject)
			{
				CurrentAsset = CurrentObject->GetClass();
			}
		}

		if (!AssetClass)
		{
			return false;
		}

		uint32 Key = HashCombine(ArrayIndex, HashCombine(GetTypeHash(Context.Property), GetTypeHash(Context.PropertyContainer)));
		auto* ClassPicker = ClassPickers.Find(Key);
		if (!ClassPicker)
		{
#if WITH_METADATA
			const FProperty* PropertyForMetadata = Context.Property;
			if (const FArrayProperty* OwnerArrayProperty = PropertyForMetadata->GetOwner<FArrayProperty>())
			{
				PropertyForMetadata = OwnerArrayProperty;
			}
			else if (const FSetProperty* OwnerSetProperty = PropertyForMetadata->GetOwner<FSetProperty>())
			{
				PropertyForMetadata = OwnerSetProperty;
			}
			else if (const FMapProperty* OwnerMapProperty = PropertyForMetadata->GetOwner<FMapProperty>())
			{
				PropertyForMetadata = OwnerMapProperty;
			}

			// NOTE: AssetClass is not used for hashing so we can defer meta class lookup here
			// no need to spam this everframe (although its not expensive)
			if (bIsSoftClassPathProperty)
			{
				const UClass* MetaClass = FindClass(PropertyForMetadata->GetMetaData("MetaClass"));
				if (MetaClass)
				{
					AssetClass = MetaClass;
				}
			}
#endif

			ClassPicker = &ClassPickers.Add(Key, FImGuiClassPicker::MakeWidget(AssetClass));

#if WITH_METADATA
			TArray<const UClass*> AllowedClasses = GetClassesFromMetadataString(PropertyForMetadata->GetMetaData(IMGUI_FNAME("AllowedClasses")));
			for (const UClass* Class : AllowedClasses)
			{
				ClassPicker->EnableFilter(FImGuiAllowedClassFilter(Class));
			}

			TArray<const UClass*> DisallowedClasses = GetClassesFromMetadataString(PropertyForMetadata->GetMetaData(IMGUI_FNAME("DisallowedClasses")));
			for (const UClass* Class : DisallowedClasses)
			{
				ClassPicker->EnableFilter(FImGuiDisallowedClassFilter(Class));
			}

			const FString& AllowAbstractClasses = PropertyForMetadata->GetMetaData(IMGUI_FNAME("AllowAbstract"));
			if (AllowAbstractClasses.TrimStartAndEnd().Compare("false", ESearchCase::IgnoreCase) == 0)
			{
				ClassPicker->EnableFilter(FImGuiDisallowAbstractClassFilter());
			}

			const FString& MustImplementInterfaceClassString = PropertyForMetadata->GetMetaData(IMGUI_FNAME("MustImplement"));
			const UClass* MustImplementInterfaceClass = FindClass(MustImplementInterfaceClassString);
			if (MustImplementInterfaceClass)
			{
				ClassPicker->EnableFilter(FImGuiRequiredInterfaceFilter(MustImplementInterfaceClass));
			}
#endif

			// disable abstract class as we won't be able to create UObjects using them
			if (bIsInstancedObjectProperty)
			{
				ClassPicker->EnableFilter(FImGuiDisallowAbstractClassFilter());
			}
		}

		bool bShowIcons = !bIsInstancedObjectProperty;
		if (const FMapProperty* OwnerMapProperty = Context.Property->GetOwner<FMapProperty>())
		{
			if (OwnerMapProperty->KeyProp == Context.Property)
			{
				bShowIcons = false;
			}
		}

		if ((ImGui::GetCurrentContext()->NextItemData.HasFlags & ImGuiNextItemDataFlags_HasWidth) == 0)
		{
			ImGui::SetNextItemWidth(FMath::Clamp(ContentRegionAvailWidth, 100.f, 300.f));
		}
		bModified = ClassPicker->Draw(Context.TickContext, "##Class", CurrentAsset, !bShowIcons ? EImGuiClassPickerFlags::DisableIcons : EImGuiClassPickerFlags::None);
		if (bModified)
		{
			if (ClassProperty)
			{
				TObjectPtr<UObject> NewValue = CurrentAsset.LoadSynchronous();
				bModified = TrySetPropertyValue(Context, ArrayIndex, ClassProperty, NewValue);
			}
			else if (SoftClassProperty)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, SoftClassProperty, CurrentAsset);

			}
			else if (bIsSoftClassPathProperty)
			{
				FSoftClassPath NewValue = CurrentAsset.ToSoftObjectPath().ToString();
				bModified = TrySetPropertyValue(Context, ArrayIndex, &NewValue);
			}
			else if (bIsInstancedObjectProperty)
			{
				// TODO: not sure if this is the best way to handle this
				const UClass* Class = Cast<UClass>(CurrentAsset.LoadSynchronous());
				if (Class)
				{
					TObjectPtr<UObject> NewValue = NewObject<UObject>(Context.Object, Class);
					bModified = TrySetPropertyValue(Context, ArrayIndex, ObjectProperty, NewValue);
				}
			}
		}

		return true;
	}

	// TODO: this is all very hacky atm
	// Need to handle defer edits, handling set/map collisions, more property types...
	bool DrawPropertyWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float ContentRegionAvailWidth)
	{
		FImGuiTickScope TickScope{ Context.TickContext };

		ArrayIndex = FMath::Max(0, ArrayIndex);

		bool bModified = false;

		FImGuiTickContext* TickContext = Context.TickContext;
		const FProperty* Property = Context.Property;
		void* Container = Context.PropertyContainer;

		if (ContentRegionAvailWidth < 0.f)
		{
			ContentRegionAvailWidth = ImGui::GetContentRegionAvail().x;
		}

		if (DrawEnumWidget(Context, ArrayIndex, bModified, ContentRegionAvailWidth))
		{
		}
#if WITH_METADATA
		else if (DrawComboOptionsWidget(Context, ArrayIndex, bModified, ContentRegionAvailWidth))
		{
		}
#endif
		else if (const FStrProperty* StrProperty = CastField<FStrProperty>(Property))
		{
			const FString& PropertyValue = StrProperty->GetPropertyValue_InContainer(Container, ArrayIndex);
			if (const char* NewValue = DrawStringWidget(Context, ArrayIndex, PropertyValue, ContentRegionAvailWidth))
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, StrProperty, FString(NewValue));
			}
		}
		else if (const FNameProperty* NameProperty = CastField<FNameProperty>(Property))
		{
			FName PropertyValue = NameProperty->GetPropertyValue_InContainer(Container, ArrayIndex);
			if (const char* NewValue = DrawStringWidget(Context, ArrayIndex, PropertyValue.ToString(), ContentRegionAvailWidth))
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, NameProperty, FName(NewValue));
			}
		}
		else if (const FTextProperty* TextProperty = CastField<FTextProperty>(Property))
		{
			FText PropertyValue = TextProperty->GetPropertyValue_InContainer(Container, ArrayIndex);
			if (const char* NewValue = DrawStringWidget(Context, ArrayIndex, PropertyValue.ToString(), ContentRegionAvailWidth))
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, TextProperty, FText::FromString(NewValue));
			}
		}
		else if (DrawNumericWidget<uint8>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<uint16>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<uint32>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<int8>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<int16>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<int32>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<float>(Context, ArrayIndex, bModified, ContentRegionAvailWidth)	||
				 DrawNumericWidget<double>(Context, ArrayIndex, bModified, ContentRegionAvailWidth))
		{
		}
		else if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
		{
			bool Value = BoolProperty->GetPropertyValue_InContainer(Container, ArrayIndex);

			FImGui::OffsetCursorY(1.f);
			bModified = FImGui::CheckBox(TickContext, "##Bool", &Value, FImGui::GetCheckBoxStyle());
			if (bModified)
			{
				bModified = TrySetPropertyValue(Context, ArrayIndex, BoolProperty, Value);
			}
		}
		else if (DrawClassPicker(Context, ArrayIndex, bModified, ContentRegionAvailWidth))
		{
		}
		else if (DrawAssetPicker(Context, ArrayIndex, bModified, ContentRegionAvailWidth))
		{
		}
		else
		{
			FImGui::TextBlock("NOT IMPLEMENTED!");
		}

		return bModified;
	}
}