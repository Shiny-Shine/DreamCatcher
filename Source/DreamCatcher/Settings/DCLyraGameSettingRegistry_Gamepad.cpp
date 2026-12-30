// Copyright Epic Games, Inc. All Rights Reserved.

#include "CommonInputBaseTypes.h"
#include "DataSource/GameSettingDataSource.h"
#include "EditCondition/WhenCondition.h"
#include "GameFramework/InputSettings.h"
#include "GameSettingCollection.h"
#include "GameSettingValueDiscreteDynamic.h"
#include "GameSettingValueScalarDynamic.h"
#include "Settings/DCLyraGameSettingRegistry.h"
#include "Settings/DCLyraSettingsLocal.h"
#include "Settings/DCSettingsShared.h"
#include "NativeGameplayTags.h"
#include "Player/DCLocalPlayer.h"

#define LOCTEXT_NAMESPACE "Lyra"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Platform_Trait_Input_SupportsGamepad, "Platform.Trait.Input.SupportsGamepad");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Platform_Trait_Input_SupportsTriggerHaptics, "Platform.Trait.Input.SupportsTriggerHaptics");

UGameSettingCollection* UDCLyraGameSettingRegistry::InitializeGamepadSettings(UDCLocalPlayer* InLocalPlayer)
{
	UGameSettingCollection* Screen = NewObject<UGameSettingCollection>();
	Screen->SetDevName(TEXT("GamepadCollection"));
	Screen->SetDisplayName(LOCTEXT("GamepadCollection_Name", "게임패드"));
	Screen->Initialize(InLocalPlayer);

	// Hardware
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* Hardware = NewObject<UGameSettingCollection>();
		Hardware->SetDevName(TEXT("HardwareCollection"));
		Hardware->SetDisplayName(LOCTEXT("HardwareCollection_Name", "장치"));
		Screen->AddSetting(Hardware);
			
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic* Setting = NewObject<UGameSettingValueDiscreteDynamic>();
			Setting->SetDevName(TEXT("ControllerHardware"));
			Setting->SetDisplayName(LOCTEXT("ControllerHardware_Name", "컨트롤러 종류"));
			Setting->SetDescriptionRichText(LOCTEXT("ControllerHardware_Description", "사용 중인 컨트롤러의 종류입니다."));
			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetControllerPlatform));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetControllerPlatform));
			
			if (UCommonInputPlatformSettings* PlatformInputSettings = UPlatformSettingsManager::Get().GetSettingsForPlatform<UCommonInputPlatformSettings>())
			{
				const TArray<TSoftClassPtr<UCommonInputBaseControllerData>>& ControllerDatas = PlatformInputSettings->GetControllerData();
				for (TSoftClassPtr<UCommonInputBaseControllerData> ControllerDataPtr : ControllerDatas)
				{
					if (TSubclassOf<UCommonInputBaseControllerData> ControllerDataClass = ControllerDataPtr.LoadSynchronous())
					{
						const UCommonInputBaseControllerData* ControllerData = ControllerDataClass.GetDefaultObject();
						if (ControllerData->InputType == ECommonInputType::Gamepad)
						{
							Setting->AddDynamicOption(ControllerData->GamepadName.ToString(), ControllerData->GamepadDisplayName);
						}
					}
				}

				// Add the setting if we can select more than one game controller type on this platform
				// and we are allowed to change it
				if (Setting->GetDynamicOptions().Num() > 1 && PlatformInputSettings->CanChangeGamepadType())
				{
					Hardware->AddSetting(Setting);

					const FName CurrentControllerPlatform = GetDefault<UDCLyraSettingsLocal>()->GetControllerPlatform();
					if (CurrentControllerPlatform == NAME_None)
					{
						Setting->SetDiscreteOptionByIndex(0);
					}
					else
					{
						Setting->SetDefaultValueFromString(CurrentControllerPlatform.ToString());
					}
				}
			}
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("GamepadVibration"));
			Setting->SetDisplayName(LOCTEXT("GamepadVibration_Name", "진동"));
			Setting->SetDescriptionRichText(LOCTEXT("GamepadVibration_Description", "컨트롤러 진동을 켜거나 끕니다."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetForceFeedbackEnabled));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetForceFeedbackEnabled));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetForceFeedbackEnabled());

			Hardware->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("InvertVerticalAxis_Gamepad"));
			Setting->SetDisplayName(LOCTEXT("InvertVerticalAxis_Gamepad_Name", "상하 반전"));
			Setting->SetDescriptionRichText(LOCTEXT("InvertVerticalAxis_Gamepad_Description", "시점의 상하 방향을 반대로 바꿉니다."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetInvertVerticalAxis));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetInvertVerticalAxis));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetInvertVerticalAxis());

			Hardware->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("InvertHorizontalAxis_Gamepad"));
			Setting->SetDisplayName(LOCTEXT("InvertHorizontalAxis_Gamepad_Name", "좌우 반전"));
			Setting->SetDescriptionRichText(LOCTEXT("InvertHorizontalAxis_Gamepad_Description", "시점의 좌우 방향을 반대로 바꿉니다."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetInvertHorizontalAxis));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetInvertHorizontalAxis));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetInvertHorizontalAxis());

			Hardware->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
	}

	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* GamepadBinding = NewObject<UGameSettingCollection>();
		GamepadBinding->SetDevName(TEXT("GamepadBindingCollection"));
		GamepadBinding->SetDisplayName(LOCTEXT("GamepadBindingCollection_Name", "조작"));
		Screen->AddSetting(GamepadBinding);
	}

	// Basic - Look Sensitivity
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* BasicSensitivity = NewObject<UGameSettingCollection>();
		BasicSensitivity->SetDevName(TEXT("BasicSensitivityCollection"));
		BasicSensitivity->SetDisplayName(LOCTEXT("BasicSensitivityCollection_Name", "감도"));
		Screen->AddSetting(BasicSensitivity);

		const FText EGamepadSensitivityText[] = {
			FText::GetEmpty(),
			LOCTEXT("EFortGamepadSensitivity_Slow", "1 (느림)"),
			LOCTEXT("EFortGamepadSensitivity_SlowPlus", "2 (느림+)"),
			LOCTEXT("EFortGamepadSensitivity_SlowPlusPlus", "3 (느림++)"),
			LOCTEXT("EFortGamepadSensitivity_Normal", "4 (보통)"),
			LOCTEXT("EFortGamepadSensitivity_NormalPlus", "5 (보통+)"),
			LOCTEXT("EFortGamepadSensitivity_NormalPlusPlus", "6 (보통++)"),
			LOCTEXT("EFortGamepadSensitivity_Fast", "7 (빠름)"),
			LOCTEXT("EFortGamepadSensitivity_FastPlus", "8 (빠름+)"),
			LOCTEXT("EFortGamepadSensitivity_FastPlusPlus", "9 (빠름++)"),
			LOCTEXT("EFortGamepadSensitivity_Insane", "10 (매우 빠름)"),
		};
		
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Enum* Setting = NewObject<UGameSettingValueDiscreteDynamic_Enum>();
			Setting->SetDevName(TEXT("LookSensitivityPreset"));
			Setting->SetDisplayName(LOCTEXT("LookSensitivityPreset_Name", "시점 감도"));
			Setting->SetDescriptionRichText(LOCTEXT("LookSensitivityPreset_Description", "시점이 돌아가는 속도입니다."));
			
			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetGamepadLookSensitivityPreset));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetLookSensitivityPreset));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetGamepadLookSensitivityPreset());

			for (int32 PresetIndex = 1; PresetIndex < (int32)EDCGamepadSensitivity::MAX; PresetIndex++)
			{
				Setting->AddEnumOption(static_cast<EDCGamepadSensitivity>(PresetIndex), EGamepadSensitivityText[PresetIndex]);
			}
			
			BasicSensitivity->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Enum* Setting = NewObject<UGameSettingValueDiscreteDynamic_Enum>();
			Setting->SetDevName(TEXT("LookSensitivityPresetAds"));
			Setting->SetDisplayName(LOCTEXT("LookSensitivityPresetAds_Name", "조준 중 감도"));
			Setting->SetDescriptionRichText(LOCTEXT("LookSensitivityPresetAds_Description", "조준하는 동안 시점이 돌아가는 속도입니다."));
			
			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetGamepadTargetingSensitivityPreset));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetGamepadTargetingSensitivityPreset));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetGamepadTargetingSensitivityPreset());

			for (int32 PresetIndex = 1; PresetIndex < (int32)EDCGamepadSensitivity::MAX; PresetIndex++)
			{
				Setting->AddEnumOption(static_cast<EDCGamepadSensitivity>(PresetIndex), EGamepadSensitivityText[PresetIndex]);
			}

			BasicSensitivity->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
	}

	// Dead Zone
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* DeadZone = NewObject<UGameSettingCollection>();
		DeadZone->SetDevName(TEXT("DeadZoneCollection"));
		DeadZone->SetDisplayName(LOCTEXT("DeadZoneCollection_Name", "스틱 입력 무시 범위"));
		Screen->AddSetting(DeadZone);

		//----------------------------------------------------------------------------------
		{
			UGameSettingValueScalarDynamic* Setting = NewObject<UGameSettingValueScalarDynamic>();
			Setting->SetDevName(TEXT("MoveStickDeadZone"));
			Setting->SetDisplayName(LOCTEXT("MoveStickDeadZone_Name", "왼쪽 스틱"));
			Setting->SetDescriptionRichText(LOCTEXT("MoveStickDeadZone_Description", "스틱 중앙에서 입력을 무시할 범위입니다. 너무 낮으면 스틱에서 손을 떼도 캐릭터가 계속 움직일 수 있습니다."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetGamepadMoveStickDeadZone));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetGamepadMoveStickDeadZone));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetGamepadMoveStickDeadZone());
			Setting->SetDisplayFormat(UGameSettingValueScalarDynamic::ZeroToOnePercent);
			Setting->SetMinimumLimit(0.05);
			Setting->SetMaximumLimit(0.95);

			DeadZone->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueScalarDynamic* Setting = NewObject<UGameSettingValueScalarDynamic>();
			Setting->SetDevName(TEXT("LookStickDeadZone"));
			Setting->SetDisplayName(LOCTEXT("LookStickDeadZone_Name", "오른쪽 스틱"));
			Setting->SetDescriptionRichText(LOCTEXT("LookStickDeadZone_Description", "스틱 중앙에서 입력을 무시할 범위입니다. 너무 낮으면 스틱에서 손을 떼도 시점이 계속 움직일 수 있습니다."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetGamepadLookStickDeadZone));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetGamepadLookStickDeadZone));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetGamepadLookStickDeadZone());
			Setting->SetDisplayFormat(UGameSettingValueScalarDynamic::ZeroToOnePercent);
			Setting->SetMinimumLimit(0.05);
			Setting->SetMaximumLimit(0.95);

			DeadZone->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
	}

	// Gamepad Input API
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* GamepadInputAPI = NewObject<UGameSettingCollection>();
		GamepadInputAPI->SetDevName(TEXT("GamepadInputAPI"));
		GamepadInputAPI->SetDisplayName(LOCTEXT("GamepadInputAPI_Name", "게임패드 입력 방식"));
		Screen->AddSetting(GamepadInputAPI);

		// Enum option for which input API to use
		{
			UGameSettingValueDiscreteDynamic_Enum* Setting = NewObject<UGameSettingValueDiscreteDynamic_Enum>();
			Setting->SetDevName(TEXT("GamepadInputAPI_Option"));
			Setting->SetDisplayName(LOCTEXT("GamepadInputAPI_Option_Name", "게임패드 입력 방식"));
			Setting->SetDescriptionRichText(LOCTEXT("GamepadInputAPI_Option_Description", "PC에서 게임패드 입력을 처리하는 방식을 고릅니다.\n\n게임패드가 인식되지 않을 때 바꿔 보세요.\n\n게임을 다시 시작해야 적용됩니다."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetGamepadInputAPIOption));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetGamepadInputAPIOption));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetGamepadInputAPIOption());

			// This feature is only available on PC
			const TSharedRef<FWhenCondition> WhenPlatformSupportsChangingGamepadAPI = MakeShared<FWhenCondition>(
			[](const ULocalPlayer*, FGameSettingEditableState& InOutEditState)
			{
				// GameInput is unavailable on WinArm64 now, this is expected to change by mid 2026.
				if (!PLATFORM_WINDOWS || (PLATFORM_CPU_ARM_FAMILY && !PLATFORM_WINDOWS_ARM64EC) )
				{
					InOutEditState.Kill(TEXT("Platform does not support changing gamepad input API"));
				}

				PRAGMA_DISABLE_DEPRECATION_WARNINGS
				if (!GetDefault<UInputSettings>()->bEnablePreferredInputAPIPreferences)
				{
					InOutEditState.Kill(TEXT("Project does not have bEnablePreferredInputAPIPreferences enabled."));
				}
				PRAGMA_ENABLE_DEPRECATION_WARNINGS
			});

			Setting->AddEditCondition(WhenPlatformSupportsChangingGamepadAPI);
			
			Setting->AddEnumOption(EDCGamepadInputAPIOption::Legacy, LOCTEXT("GamepadAPI_Option_Legacy", "XInput + DualShock"));
			Setting->AddEnumOption(EDCGamepadInputAPIOption::Modern, LOCTEXT("GamepadAPI_Option_Modern", "Game Input"));

			GamepadInputAPI->AddSetting(Setting);
		}
	}

	return Screen;
}

#undef LOCTEXT_NAMESPACE
