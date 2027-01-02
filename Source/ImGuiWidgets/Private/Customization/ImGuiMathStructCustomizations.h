// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#include "ImGuiPluginTypes.h"
#include "ImGuiPropertyWidget.h"

namespace ImGuiMathStructCustomizations
{
	struct FVectorCustomization
	{
		template <int32 NumComponents>
		static void MultiComponentSpinbox(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float AvailableContentWidth)
		{
			FImGuiNamedScope ContentScope{ IMGUI_FNAME("Content") };

			const float ItemSpacing = ImGui::GetStyle().ItemSpacing.x * 0.5f;
			AvailableContentWidth -= ((float)NumComponents - 1.f) * ItemSpacing;
			const float ItemWidth = FMath::Clamp(FMath::CeilToFloat(AvailableContentWidth / (float)NumComponents), 32.f, 128.f);

			ImGui::PushStyleVarX(ImGuiStyleVar_ItemSpacing, ItemSpacing);

			const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);
			void* StructContainer = StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
			const void* StructContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
			ImGui::BeginGroup();
			FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));
			for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
			{
				FImGuiNamedScope Scope{ GetTypeHash(*It) };

				FImGuiPropertyDrawContext MemberPropContext = Context;
				MemberPropContext.SetInnerProperty(*It, StructContainer, StructContainer_CDO, Context.PropertyContainer);
				ImGui::SetNextItemWidth(ItemWidth);
				ImGuiPropertyWidget::DrawPropertyWidget(MoveTemp(MemberPropContext), INDEX_NONE);

				ImGui::SameLine();
			}
			ImGui::EndGroup();

			ImGui::PopStyleVar();
		}

		static void Register()
		{
			FImGuiPropertyTypeCustomization Customization{};

			// float properties
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Vector2f, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Vector3f, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Vector4f, Customization);
			}

			// double properties
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Vector2D, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Vector, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Vector4, Customization);
			}

			// int properties
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_IntVector2, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_IntVector, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_IntVector4, Customization);
			}

			// uint properties (not exposed?)
			if (0)
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_UintVector2, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_UintVector2, Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_UintVector4, Customization);
			}
		}
	};

	struct FRotatorCustomization
	{
		template <typename TRotatorType>
		static TArrayView<const FProperty*> GetSortedChildProperties(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
		{
			static const UScriptStruct* Struct = TVariantStructure<TRotatorType>::Get();
			check(Struct);

			static TArray<const FProperty*> ChildProperties =
			{
				Struct->FindPropertyByName("Roll"),
				Struct->FindPropertyByName("Pitch"),
				Struct->FindPropertyByName("Yaw"),
			};
			return ChildProperties;
		}

		template <typename TRotatorType>
		static void RotatorSpinbox(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float AvailableContentWidth)
		{
			FImGuiNamedScope ContentScope{ IMGUI_FNAME("Content") };

			TArrayView<const FProperty*> ChildProperties = GetSortedChildProperties<TRotatorType>(Context, ArrayIndex);

			const int32 NumComponents = ChildProperties.Num();
			const float ItemSpacing = ImGui::GetStyle().ItemSpacing.x * 0.5f;
			AvailableContentWidth -= ((float)NumComponents - 1.f) * ItemSpacing;
			const float ItemWidth = FMath::Clamp(FMath::CeilToFloat(AvailableContentWidth / (float)NumComponents), 32.f, 128.f);

			ImGui::PushStyleVarX(ImGuiStyleVar_ItemSpacing, ItemSpacing);

			const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);
			void* StructContainer = StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
			const void* StructContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
			ImGui::BeginGroup();
			FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f));
			for (const FProperty* ChildProperty : ChildProperties)
			{
				FImGuiNamedScope Scope{ GetTypeHash(ChildProperty) };

				FImGuiPropertyDrawContext MemberPropContext = Context;
				MemberPropContext.SetInnerProperty(ChildProperty, StructContainer, StructContainer_CDO, Context.PropertyContainer);
				ImGui::SetNextItemWidth(ItemWidth);
				ImGuiPropertyWidget::DrawPropertyWidget(MoveTemp(MemberPropContext), INDEX_NONE);

				ImGui::SameLine();
			}
			ImGui::EndGroup();

			ImGui::PopStyleVar();
		}

		static void Register()
		{
			FImGuiPropertyTypeCustomization Customization{};

			Customization.CustomValueContentFunc = &RotatorSpinbox<FRotator3f>;
			Customization.GetSortedChildProperties = &GetSortedChildProperties<FRotator3f>;
			ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Rotator3f, Customization);

			Customization.CustomValueContentFunc = &RotatorSpinbox<FRotator>;
			Customization.GetSortedChildProperties = &GetSortedChildProperties<FRotator>;
			ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Rotator, Customization);
		}
	};

	void Register()
	{
		FVectorCustomization::Register();
		FRotatorCustomization::Register();
	}
}
