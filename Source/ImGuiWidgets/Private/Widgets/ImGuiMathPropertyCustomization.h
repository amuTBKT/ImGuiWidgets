// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#include "ImGuiPropertyWidget.h"
#include "ImGuiSubsystem.h"

namespace ImGuiMathPropertyCustomization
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

	struct FVectorCustomization
	{
		static void Register()
		{
			FImGuiPropertyTypeCustomization Customization{};

			// float properties
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Vector2f", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Vector3f", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Vector4f", Customization);
			}

			// double properties
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Vector2D", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Vector", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Vector4", Customization);
			}

			// int properties
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("IntVector2", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("IntVector", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("IntVector4", Customization);
			}

			// uint properties (not exposed?)
			if (0)
			{
				Customization.CustomValueContentFunc = &MultiComponentSpinbox<2>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("UintVector2", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("UintVector2", Customization);

				Customization.CustomValueContentFunc = &MultiComponentSpinbox<4>;
				ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("UintVector4", Customization);
			}
		}
	};

	struct FRotatorCustomization
	{
		static void Register()
		{
			FImGuiPropertyTypeCustomization Customization{};

			Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
			ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Rotator3f", Customization);

			Customization.CustomValueContentFunc = &MultiComponentSpinbox<3>;
			ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("Rotator3", Customization);
		}
	};

	void Register()
	{
		FVectorCustomization::Register();
		FRotatorCustomization::Register();
	}
}
