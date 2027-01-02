// Copyright 2026 Amit Kumar Mehar. All Rights Reserved.

#include "ImGuiPluginTypes.h"
#include "ImGuiWidgets.h"
#include "ImGuiPropertyWidget.h"

#include "Engine/Engine.h"
#include "Styling/StyleColors.h"
#include "Widgets/Colors/SColorPicker.h"

namespace ImGuiColorStructCustomizations
{
	struct FColorPickerCallbackParams
	{
		TWeakObjectPtr<UObject> Object;
		const FStructProperty* Property = nullptr;
		void* PropertyContainer = nullptr;
		void* OwnerPropertyContainer = nullptr;
		int32 ArrayIndex = INDEX_NONE;
	};

	static void OnColorCommitted(FLinearColor NewColor, FColorPickerCallbackParams Params)
	{
		UObject* Object = Params.Object.Get();
		if (!Object)
		{
			return;
		}

		const bool bIsLinearColor = Params.Property->Struct->GetFName() == NAME_LinearColor;
		if (bIsLinearColor)
		{
			ImGuiPropertyUtils::TrySetPropertyValue(Object, Params.Property, Params.PropertyContainer, Params.ArrayIndex, &NewColor, Params.OwnerPropertyContainer);
		}
		else
		{
			const bool bSRGB = true;
			FColor NewFColor = NewColor.ToFColor(bSRGB);
			ImGuiPropertyUtils::TrySetPropertyValue(Object, Params.Property, Params.PropertyContainer, Params.ArrayIndex, &NewFColor, Params.OwnerPropertyContainer);
		}
	}

	static void DrawColorWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float AvailableContentWidth)
	{
		FImGuiNamedScope ContentScope{ IMGUI_FNAME("Content") };

		const float ItemSpacing = ImGui::GetStyle().ItemSpacing.x * 0.5f;
		const float ItemWidth = FMath::Clamp(AvailableContentWidth, 32.f, 128.f);

		ArrayIndex = ImGuiPropertyUtils::IsStaticArrayProperty(Context.Property) ? ArrayIndex : 0;
		const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);

		const bool bIsLinearColor = StructProperty->Struct->GetFName() == NAME_LinearColor;
		FLinearColor CurrentColor;
		if (bIsLinearColor)
		{
			CurrentColor = *StructProperty->ContainerPtrToValuePtr<FLinearColor>(Context.PropertyContainer, ArrayIndex);
		}
		else
		{
			FColor Color = *StructProperty->ContainerPtrToValuePtr<FColor>(Context.PropertyContainer, ArrayIndex);
			CurrentColor = FLinearColor::FromSRGBColor(Color);
		}

		ImGui::BeginGroup();
		FImGui::OffsetCursorY(FMath::CeilToFloat((Context.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f) + 1.f);
		const bool bOpenColorPicker = ImGui::InvisibleButton("ColorPicker", ImVec2(ItemWidth, 22.f));
		{
			const float RectMinX = ImGui::GetItemRectMin().x;
			const float RectMidX = RectMinX + ItemWidth * 0.5f;
			const float RectMaxX = ImGui::GetItemRectMax().x;
			const float RectMinY = ImGui::GetItemRectMin().y;
			const float RectMaxY = ImGui::GetItemRectMax().y;

			const ImU32 ColorU32 = CurrentColor.ToFColorSRGB().DWColor();
			const ImU32 OpaqueColorU32 = CurrentColor.ToFColorSRGB().DWColor()|IM_COL32_A_MASK;
			const float MaxRGB = FMath::Max3(CurrentColor.R, CurrentColor.G, CurrentColor.B);

			if (CurrentColor.A < 1.f)
			{
				const FSlateBrush* BackgroundBrush = FAppStyle::Get().GetBrush("ColorPicker.RoundedAlphaBackground");
				FImGui::DrawSlateBrush(Context.TickContext, *BackgroundBrush, ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
			}

			ImDrawList* DrawList = ImGui::GetWindowDrawList();
			if (MaxRGB > 1.f)
			{
				FLinearColor NormalizedColor = CurrentColor / MaxRGB;
				NormalizedColor.A = CurrentColor.A;
				const ImU32 NormalizedColorU32 = NormalizedColor.ToFColorSRGB().DWColor();

				auto AddGradient = [&](float MinX, float MaxX, ImU8 Alpha, ImU32 Col0, ImU32 Col1, float Rounding, ImDrawFlags DrawFlags)
					{
						int32 VertexStartIndex = DrawList->VtxBuffer.Size;
						DrawList->AddRectFilled(ImVec2(MinX, RectMinY), ImVec2(MaxX, RectMaxY), IM_COL32(255, 255, 255, Alpha), Rounding, DrawFlags);
						int32 VertexEndIndex = DrawList->VtxBuffer.Size;
						ImGui::ShadeVertsLinearColorGradientKeepAlpha(DrawList, VertexStartIndex, VertexEndIndex, ImVec2(MinX, RectMinY), ImVec2(MaxX, RectMinY), Col0, Col1);
					};

				const ImU8 Alpha = (ColorU32 & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT;
				AddGradient(RectMinX, (RectMidX + RectMinX) * 0.5f, Alpha, NormalizedColorU32, ColorU32, 4.f, ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundBottomLeft);
				AddGradient((RectMidX + RectMinX) * 0.5f, RectMidX, Alpha, ColorU32, NormalizedColorU32, 0.f, ImDrawFlags_None);

				AddGradient(RectMidX, (RectMidX + RectMaxX) * 0.5f, 255, NormalizedColorU32, ColorU32, 0.f, ImDrawFlags_None);
				AddGradient((RectMidX + RectMaxX) * 0.5f, RectMaxX, 255, ColorU32, NormalizedColorU32, 4.f, ImDrawFlags_RoundTopRight | ImDrawFlags_RoundBottomRight);
			}
			else
			{
				DrawList->AddRectFilled(ImGui::GetItemRectMin(), ImVec2(RectMidX, RectMaxY), ColorU32, 4.f, ImDrawFlags_RoundTopLeft | ImDrawFlags_RoundBottomLeft);
				DrawList->AddRectFilled(ImVec2(RectMidX, RectMinY), ImGui::GetItemRectMax(), OpaqueColorU32, 4.f, ImDrawFlags_RoundTopRight | ImDrawFlags_RoundBottomRight);
			}

			const ImU32 HoveredOutlineColor = FImGui::GetSlateColorU32(Context.TickContext, EStyleColor::Hover);
			const ImU32 DefaultOutlineColor = FImGui::GetSlateColorU32(Context.TickContext, EStyleColor::InputOutline);
			ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), ImGui::IsItemHovered() ? HoveredOutlineColor : DefaultOutlineColor, 4.f);
		}
		ImGui::EndGroup();

		if (bOpenColorPicker)
		{
			FColorPickerCallbackParams CallbackParams{};
			CallbackParams.Object = Context.Object;
			CallbackParams.Property = StructProperty;
			CallbackParams.PropertyContainer = Context.PropertyContainer;
			CallbackParams.OwnerPropertyContainer = Context.OwnerPropertyContainer;
			CallbackParams.ArrayIndex = ArrayIndex;

			FColorPickerArgs ColorPickerArgs = FColorPickerArgs(CurrentColor, FOnLinearColorValueChanged::CreateStatic(&OnColorCommitted, MoveTemp(CallbackParams)));
			ColorPickerArgs.bUseAlpha = true;
			ColorPickerArgs.bOnlyRefreshOnOk = false;
			ColorPickerArgs.bOnlyRefreshOnMouseUp = true;
			ColorPickerArgs.bExpandAdvancedSection = true;
			ColorPickerArgs.DisplayGamma = TAttribute<float>::Create(TAttribute<float>::FGetter::CreateUObject(GEngine, &UEngine::GetDisplayGamma));
			OpenColorPicker(ColorPickerArgs);
		}
	}

	namespace FColorCustomization
	{
		static TArrayView<const FProperty*> GetSortedChildProperties(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
		{
			static const UScriptStruct* Struct = TBaseStructure<FColor>::Get();
			check(Struct);

			static TArray<const FProperty*> ChildProperties =
			{
				Struct->FindPropertyByName("R"),
				Struct->FindPropertyByName("G"),
				Struct->FindPropertyByName("B"),
				Struct->FindPropertyByName("A"),
			};
			return ChildProperties;
		}
	}

	namespace FSlateColorCustomization
	{
		static void DrawWidget(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex, float AvailableContentWidth)
		{
			FImGuiNamedScope ContentScope{ IMGUI_FNAME("Content") };

			const FStructProperty* StructProperty = CastFieldChecked<FStructProperty>(Context.Property);
			void* StructContainer = StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);
			const void* StructContainer_CDO = !Context.PropertyContainer_CDO ? nullptr : StructProperty->ContainerPtrToValuePtr<void>(Context.PropertyContainer_CDO, ImGuiPropertyUtils::IsStaticArrayProperty(StructProperty) ? ArrayIndex : 0);

			{
				const FProperty* SpecifiedColorProperty = StructProperty->Struct->FindPropertyByName("SpecifiedColor");
				FImGuiPropertyDrawContext MemberPropContext = Context;
				MemberPropContext.SetInnerProperty(SpecifiedColorProperty, StructContainer, StructContainer_CDO, Context.PropertyContainer);
				MemberPropContext.RowHeight = FMath::Max(MemberPropContext.RowHeight, Context.RowHeight);

				DrawColorWidget(MemberPropContext, INDEX_NONE, AvailableContentWidth);
			}
			FImGui::SameLine(-ImGui::GetStyle().ItemSpacing.x * 0.5f);
			ImGui::BeginGroup();
			{
				const FEnumProperty* ColorUseRuleProperty = CastFieldChecked<FEnumProperty>(StructProperty->Struct->FindPropertyByName("ColorUseRule"));
				FImGuiPropertyDrawContext MemberPropContext = Context;
				MemberPropContext.SetInnerProperty(ColorUseRuleProperty, StructContainer, StructContainer_CDO, Context.PropertyContainer);
				MemberPropContext.RowHeight = FMath::Max(MemberPropContext.RowHeight, Context.RowHeight);

				void* ValuePtr = ColorUseRuleProperty->ContainerPtrToValuePtr<void>(MemberPropContext.PropertyContainer, 0);
				int32 ColorUseRuleValue = ColorUseRuleProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(ValuePtr);

				bool bIsChecked = ColorUseRuleValue == (int32)ESlateColorStylingMode::UseColor_Foreground;
				FImGui::OffsetCursorY(FMath::CeilToFloat((MemberPropContext.RowHeight - ImGuiPropertyWidget::DefaultRowHeight) * 0.5f) + 2.f);
				if (FImGui::CheckBox(MemberPropContext.TickContext, "Inherit", &bIsChecked, FImGui::GetCheckBoxStyle()))
				{
					int32 NewColorUseRuleValue = int32(bIsChecked ? ESlateColorStylingMode::UseColor_Foreground : ESlateColorStylingMode::UseColor_Specified);
					ImGuiPropertyWidget::TrySetPropertyValue(MemberPropContext, 0, &NewColorUseRuleValue);
				}
			}
			ImGui::EndGroup();
		}

		static TArrayView<const FProperty*> GetChildProperties(const FImGuiPropertyDrawContext& Context, int32 ArrayIndex)
		{
			static const UScriptStruct* Struct = TBaseStructure<FSlateColor>::Get();
			check(Struct);

			static const UScriptStruct* ColorStruct = CastFieldChecked<FStructProperty>(Struct->FindPropertyByName("SpecifiedColor"))->Struct;
			check(ColorStruct);

			// TODO: how the heck is this working? Don't we need to patch container pointers when returning nested properties? o_0
			static TArray<const FProperty*> ChildProperties =
			{
				ColorStruct->FindPropertyByName("R"),
				ColorStruct->FindPropertyByName("G"),
				ColorStruct->FindPropertyByName("B"),
				ColorStruct->FindPropertyByName("A"),
			};
			return ChildProperties;
		}
	}

	void Register()
	{
		FImGuiPropertyTypeCustomization Customization{};

		Customization.CustomValueContentFunc = &DrawColorWidget;
		ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_LinearColor, Customization);

		Customization.CustomValueContentFunc = &DrawColorWidget;
		Customization.GetSortedChildProperties = &FColorCustomization::GetSortedChildProperties;
		ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout(NAME_Color, Customization);

		Customization.CustomValueContentFunc = &FSlateColorCustomization::DrawWidget;
		Customization.GetSortedChildProperties = &FSlateColorCustomization::GetChildProperties;
		ImGuiPropertyWidget::RegisterCustomPropertyTypeLayout("SlateColor", Customization);
	}
}
