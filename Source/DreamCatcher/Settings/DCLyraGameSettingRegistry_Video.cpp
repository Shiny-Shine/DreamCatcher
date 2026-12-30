// Copyright Epic Games, Inc. All Rights Reserved.
#include "Settings/CustomSettings/DCLyraSettingAction_HDRCalibrationEditor.h"
#include "Settings/CustomSettings/DCLyraSettingAction_SafeZoneEditor.h"
#include "Settings/CustomSettings/DCLyraSettingValueDiscrete_Display.h"
#include "Settings/CustomSettings/DCLyraSettingValueDiscrete_MobileFPSType.h"
#include "Settings/CustomSettings/DCLyraSettingValueDiscrete_OverallQuality.h"
#include "Settings/CustomSettings/DCLyraSettingValueDiscrete_Resolution.h"
#include "DataSource/GameSettingDataSource.h"
#include "EditCondition/WhenCondition.h"
#include "EditCondition/WhenPlatformHasTrait.h"
#include "EditCondition/WhenPlayingAsPrimaryPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameSettingCollection.h"
#include "GameSettingValueDiscreteDynamic.h"
#include "HDRHelper.h"
#include "Settings/DCLyraGameSettingRegistry.h"
#include "Settings/DCLyraSettingsLocal.h"
#include "Settings/DCSettingsShared.h"
#include "NativeGameplayTags.h"
#include "Performance/DCLyraPerformanceSettings.h"
#include "Player/DCLocalPlayer.h"
#include "RHIGlobals.h"

#if PLATFORM_WINDOWS
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#define SUPPORTS_DISPLAY_SETTING 1
#else
#define SUPPORTS_DISPLAY_SETTING 0
#endif

#define LOCTEXT_NAMESPACE "Lyra"

UE_DEFINE_GAMEPLAY_TAG_STATIC(GameSettings_Action_EditSafeZone, "GameSettings.Action.EditSafeZone");
UE_DEFINE_GAMEPLAY_TAG_STATIC(GameSettings_Action_EditBrightness, "GameSettings.Action.EditBrightness");
UE_DEFINE_GAMEPLAY_TAG_STATIC(GameSettings_Action_CalibrateHDR, "GameSettings.Action.CalibrateHDR");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Platform_Trait_SupportsWindowedMode, "Platform.Trait.SupportsWindowedMode");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Platform_Trait_NeedsBrightnessAdjustment, "Platform.Trait.NeedsBrightnessAdjustment");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Platform_Trait_SupportsCustomDynamicResolution, "Platform.Trait.SupportsCustomDynamicResolution");

//////////////////////////////////////////////////////////////////////

enum class EFramePacingEditCondition
{
	EnableIf,
	DisableIf
};

// Checks the platform-specific value for FramePacingMode
class FGameSettingEditCondition_FramePacingMode : public FGameSettingEditCondition
{
public:
	FGameSettingEditCondition_FramePacingMode(EDCLyraFramePacingMode InDesiredMode, EFramePacingEditCondition InMatchMode = EFramePacingEditCondition::EnableIf)
		: DesiredMode(InDesiredMode)
		, MatchMode(InMatchMode)
	{
	}

	virtual void GatherEditState(const ULocalPlayer * InLocalPlayer, FGameSettingEditableState & InOutEditState) const override
	{
		const EDCLyraFramePacingMode ActualMode = UDCLyraPlatformSpecificRenderingSettings::Get()->FramePacingMode;
		
		const bool bMatches = (ActualMode == DesiredMode);
		const bool bMatchesAreBad = (MatchMode == EFramePacingEditCondition::DisableIf);

		if (bMatches == bMatchesAreBad)
		{
			InOutEditState.Kill(FString::Printf(TEXT("Frame pacing mode %d didn't match requirement %d"), (int32)ActualMode, (int32)DesiredMode));
		}
	}
private:
	EDCLyraFramePacingMode DesiredMode;
	EFramePacingEditCondition MatchMode;
};

//////////////////////////////////////////////////////////////////////

// Checks the platform-specific value for FramePacingMode
class FGameSettingEditCondition_DynamicResolution : public FGameSettingEditCondition
{
public:
	FGameSettingEditCondition_DynamicResolution(EDCLyraFramePacingMode InDesiredMode, EFramePacingEditCondition InMatchMode = EFramePacingEditCondition::EnableIf)
		: DesiredMode(InDesiredMode)
		, MatchMode(InMatchMode)
	{
	}

	virtual void GatherEditState(const ULocalPlayer* InLocalPlayer, FGameSettingEditableState& InOutEditState) const override
	{
		const EDCLyraFramePacingMode ActualMode = UDCLyraPlatformSpecificRenderingSettings::Get()->FramePacingMode;

		const bool bMatches = (ActualMode == DesiredMode);
		const bool bMatchesAreBad = (MatchMode == EFramePacingEditCondition::DisableIf);

		const bool bRHISupportsDynamicResolution = GRHISupportsDynamicResolution;

		if ((bMatches == bMatchesAreBad) || (bRHISupportsDynamicResolution == false))
		{
			InOutEditState.Kill(FString::Printf(TEXT("Dynamic resolution not supported on this Platform/RHI")));
		}
	}
private:
	EDCLyraFramePacingMode DesiredMode;
	EFramePacingEditCondition MatchMode;
};

//////////////////////////////////////////////////////////////////////

// Checks the platform-specific value for bSupportsGranularVideoQualitySettings
class FGameSettingEditCondition_VideoQuality : public FGameSettingEditCondition
{
public:
	FGameSettingEditCondition_VideoQuality(const FString& InDisableString)
		: DisableString(InDisableString)
	{
	}

	virtual void GatherEditState(const ULocalPlayer* InLocalPlayer, FGameSettingEditableState& InOutEditState) const override
	{
		if (!UDCLyraPlatformSpecificRenderingSettings::Get()->bSupportsGranularVideoQualitySettings)
		{
			InOutEditState.Kill(DisableString);
		}
	}

	virtual void SettingChanged(const ULocalPlayer* LocalPlayer, UGameSetting* Setting, EGameSettingChangeReason Reason) const override
	{
		// TODO for now this applies the setting immediately
		const UDCLocalPlayer* DCLocalPlayer = CastChecked<UDCLocalPlayer>(LocalPlayer);
		DCLocalPlayer->GetLocalSettings()->ApplyScalabilitySettings();
	}

private:
	FString DisableString;
};

////////////////////////////////////////////////////////////////////////////////////

UGameSettingCollection* UDCLyraGameSettingRegistry::InitializeVideoSettings(UDCLocalPlayer* InLocalPlayer)
{
	UGameSettingCollection* Screen = NewObject<UGameSettingCollection>();
	Screen->SetDevName(TEXT("VideoCollection"));
	Screen->SetDisplayName(LOCTEXT("VideoCollection_Name", "화면"));
	Screen->Initialize(InLocalPlayer);

	UGameSettingValueDiscreteDynamic_Enum* WindowModeSetting = nullptr;
#if SUPPORTS_DISPLAY_SETTING
	UDCLyraSettingValueDiscrete_Display* DisplaySetting = nullptr;
#endif
	UDCLyraSettingValueDiscrete_Resolution* ResolutionSetting = nullptr;
#if PLATFORM_USES_DYNAMIC_HDR_SETTING
	UGameSettingValueDiscreteDynamic_Bool* AllowHDRSetting = nullptr;
#endif
	UGameSetting* MobileFPSType = nullptr;

	// Display
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* Display = NewObject<UGameSettingCollection>();
		Display->SetDevName(TEXT("DisplayCollection"));
		Display->SetDisplayName(LOCTEXT("DisplayCollection_Name", "디스플레이"));
		Screen->AddSetting(Display);

		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Enum* Setting = NewObject<UGameSettingValueDiscreteDynamic_Enum>();
			Setting->SetDevName(TEXT("WindowMode"));
			Setting->SetDisplayName(LOCTEXT("WindowMode_Name", "창 모드"));
			Setting->SetDescriptionRichText(LOCTEXT("WindowMode_Description", "창 모드에서는 창 크기를 자유롭게 바꾸고 다른 창을 함께 쓰기 편합니다. 테두리 없는 전체 화면에서는 다른 프로그램으로 쉽게 전환할 수 있습니다. 전체 화면은 다른 창을 쓰기 불편하지만 게임이 조금 더 빠르게 실행됩니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetFullscreenMode));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetFullscreenMode));
			Setting->AddEnumOption(EWindowMode::Fullscreen, LOCTEXT("WindowModeFullscreen", "전체 화면"));
			Setting->AddEnumOption(EWindowMode::WindowedFullscreen, LOCTEXT("WindowModeWindowedFullscreen", "테두리 없는 전체 화면"));
			Setting->AddEnumOption(EWindowMode::Windowed, LOCTEXT("WindowModeWindowed", "창 모드"));

			Setting->AddEditCondition(FWhenPlatformHasTrait::KillIfMissing(TAG_Platform_Trait_SupportsWindowedMode, TEXT("Platform does not support window mode")));

			WindowModeSetting = Setting;

			Display->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
#if SUPPORTS_DISPLAY_SETTING
			UDCLyraSettingValueDiscrete_Display* Setting = NewObject<UDCLyraSettingValueDiscrete_Display>();
			Setting->SetDevName(TEXT("Display"));
			Setting->SetDisplayName(LOCTEXT("Display_Name", "모니터"));
			Setting->SetDescriptionRichText(LOCTEXT("Display_Description", "게임 창을 표시할 모니터입니다."));

			Display->AddSetting(Setting);
			DisplaySetting = Setting;
#endif
		}
		//----------------------------------------------------------------------------------
		{
			UDCLyraSettingValueDiscrete_Resolution* Setting = NewObject<UDCLyraSettingValueDiscrete_Resolution>();
			Setting->SetDevName(TEXT("Resolution"));
			Setting->SetDisplayName(LOCTEXT("Resolution_Name", "해상도"));
			Setting->SetDescriptionRichText(LOCTEXT("Resolution_Description", "창 모드에서는 창의 크기를, 전체 화면에서는 출력 해상도를 정합니다. 전체 화면에서는 모니터에 따라 검은 여백이 생길 수 있습니다. 테두리 없는 전체 화면에서는 바꿀 수 없습니다."));

			Setting->AddEditDependency(WindowModeSetting);
			Setting->AddEditCondition(FWhenPlatformHasTrait::KillIfMissing(TAG_Platform_Trait_SupportsWindowedMode, TEXT("Platform does not support window mode")));
			Setting->AddEditCondition(MakeShared<FWhenCondition>([WindowModeSetting](const ULocalPlayer*, FGameSettingEditableState& InOutEditState)
			{
				if (WindowModeSetting->GetValue<EWindowMode::Type>() == EWindowMode::WindowedFullscreen)
				{
					InOutEditState.Disable(LOCTEXT("ResolutionWindowedFullscreen_Disabled", "<strong>테두리 없는 전체 화면</>에서는 바탕 화면 해상도를 그대로 사용합니다."));
				}
			}));

#if SUPPORTS_DISPLAY_SETTING
			Setting->AddEditDependency(DisplaySetting);
#endif

			Display->AddSetting(Setting);
			ResolutionSetting = Setting;
		}
		//----------------------------------------------------------------------------------
		{
			AddPerformanceStatPage(Display, InLocalPlayer);
		}
		//----------------------------------------------------------------------------------

#if PLATFORM_WINDOWS
		// On Windows, users can change window mode (and indirectly resolution) by pressing ALT+Enter.
		// Register a delegate to respond to any change so that we correctly refresh the UI.
		if (UGameInstance* GameInstance = InLocalPlayer->GetGameInstance())
		{
			if (UGameViewportClient* ViewportClient = GameInstance->GetGameViewportClient())
			{
				ViewportClient->OnWindowDisplayChanged().AddWeakLambda(Display,
					[DisplaySetting]()
					{
						if (DisplaySetting)
						{
							DisplaySetting->RefreshEditableState();
						}
					});
				ViewportClient->OnToggleFullscreen().AddWeakLambda(Display,
					[WindowModeSetting, DisplaySetting, ResolutionSetting](bool bIsFullscreen)
					{
						if (WindowModeSetting)
						{
							WindowModeSetting->RefreshEditableState();
						}
						if (DisplaySetting)
						{
							DisplaySetting->RefreshEditableState();
						}
						if (ResolutionSetting)
						{
							ResolutionSetting->RefreshEditableState();
						}
					});
			}
			if (UDCLyraSettingsLocal* GameUserSettings = InLocalPlayer->GetLocalSettings()->Get())
			{
				GameUserSettings->OnGameUserSettingsVideoRevert.AddWeakLambda(Display,
					[WindowModeSetting, DisplaySetting, ResolutionSetting]()
					{
						if (WindowModeSetting)
						{
							WindowModeSetting->RefreshEditableState();
						}
						if (DisplaySetting)
						{
							DisplaySetting->RefreshEditableState();
						}
						if (ResolutionSetting)
						{
							ResolutionSetting->RefreshEditableState();
						}
					});
			}
		}
#endif
	}

	// Graphics
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* Graphics = NewObject<UGameSettingCollection>();
		Graphics->SetDevName(TEXT("GraphicsCollection"));
		Graphics->SetDisplayName(LOCTEXT("GraphicsCollection_Name", "그래픽"));
		Screen->AddSetting(Graphics);

		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Enum* Setting = NewObject<UGameSettingValueDiscreteDynamic_Enum>();
			Setting->SetDevName(TEXT("ColorBlindMode"));
			Setting->SetDisplayName(LOCTEXT("ColorBlindMode_Name", "색각 보정"));
			Setting->SetDescriptionRichText(LOCTEXT("ColorBlindMode_Description", "아래 예시 이미지를 보면서 가장 구분하기 쉬운 보정 방식을 고르세요."));
			
			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetColorBlindMode));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetColorBlindMode));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetColorBlindMode());
			Setting->AddEnumOption(EColorBlindMode::Off, LOCTEXT("ColorBlindRotatorSettingOff", "끔"));
			Setting->AddEnumOption(EColorBlindMode::Deuteranope, LOCTEXT("ColorBlindRotatorSettingDeuteranope", "녹색각 이상"));
			Setting->AddEnumOption(EColorBlindMode::Protanope, LOCTEXT("ColorBlindRotatorSettingProtanope", "적색각 이상"));
			Setting->AddEnumOption(EColorBlindMode::Tritanope, LOCTEXT("ColorBlindRotatorSettingTritanope", "청색각 이상"));

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

			Graphics->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("ColorBlindStrength"));
			Setting->SetDisplayName(LOCTEXT("ColorBlindStrength_Name", "색각 보정 강도"));
			Setting->SetDescriptionRichText(LOCTEXT("ColorBlindStrength_Description", "아래 예시 이미지를 보면서 가장 구분하기 쉬운 강도를 고르세요."));

			Setting->SetDynamicGetter(GET_SHARED_SETTINGS_FUNCTION_PATH(GetColorBlindStrength));
			Setting->SetDynamicSetter(GET_SHARED_SETTINGS_FUNCTION_PATH(SetColorBlindStrength));
			Setting->SetDefaultValue(GetDefault<UDCSettingsShared>()->GetColorBlindStrength());
			for (int32 Index = 0; Index <= 10; Index++)
			{
				Setting->AddOption(Index, FText::AsNumber(Index));
			}

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

			Graphics->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueScalarDynamic* Setting = NewObject<UGameSettingValueScalarDynamic>();
			Setting->SetDevName(TEXT("Brightness"));
			Setting->SetDisplayName(LOCTEXT("Brightness_Name", "밝기"));
			Setting->SetDescriptionRichText(LOCTEXT("Brightness_Description", "화면 밝기를 조절합니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetDisplayGamma));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetDisplayGamma));
			Setting->SetDefaultValue(2.2);
			Setting->SetDisplayFormat([](double SourceValue, double NormalizedValue) {
				return FText::Format(LOCTEXT("BrightnessFormat", "{0}%"), (int32)FMath::GetMappedRangeValueClamped(FVector2D(0, 1), FVector2D(50, 150), NormalizedValue));
			});
			Setting->SetSourceRangeAndStep(TRange<double>(1.7, 2.7), 0.01);

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());
			Setting->AddEditCondition(FWhenPlatformHasTrait::KillIfMissing(TAG_Platform_Trait_NeedsBrightnessAdjustment, TEXT("Platform does not require brightness adjustment.")));

			Graphics->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
#if PLATFORM_USES_DYNAMIC_HDR_SETTING
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("AllowHDR"));
			Setting->SetDisplayName(LOCTEXT("AllowHDR_Name", "HDR 사용"));
			Setting->SetDescriptionRichText(LOCTEXT("AllowHDR_Description", "모니터가 지원하면 HDR로 출력합니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(IsHDREnabled));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetHDREnabled));
			Setting->SetDefaultValue(false);

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

			AllowHDRSetting = Setting;

			Graphics->AddSetting(Setting);
		}
#endif
		//----------------------------------------------------------------------------------
#if PLATFORM_USES_DYNAMIC_HDR_SETTING
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("HDRUseCalibration"));
			Setting->SetDisplayName(LOCTEXT("HDRUseCalibration_Name", "HDR 보정값 사용"));
			Setting->SetDescriptionRichText(LOCTEXT("HDRUseCalibration_Description", "운영체제 정보보다 정확할 수 있는 직접 보정한 값을 사용합니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(IsHDRCalibrationUsed));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetHDRCalibrationUsed));
			Setting->SetDefaultValue(false);

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

			Graphics->AddSetting(Setting);
		}
#endif
		//----------------------------------------------------------------------------------
#if PLATFORM_USES_DYNAMIC_HDR_SETTING
		{
			UDCLyraSettingAction_HDRCalibrationEditor* Setting = NewObject<UDCLyraSettingAction_HDRCalibrationEditor>();
			Setting->SetDevName(TEXT("HDRCalibrationEditor"));
			Setting->SetDisplayName(LOCTEXT("HDRCalibrationEditor_Name", "HDR 보정"));
			Setting->SetDescriptionRichText(LOCTEXT("HDRCalibrationEditor_Description", "모니터에 맞게 HDR을 보정합니다."));
			Setting->SetActionText(LOCTEXT("HDRCalibration_Action", "HDR 화면 보정"));
			Setting->SetNamedAction(GameSettings_Action_CalibrateHDR);

			Setting->AddEditDependency(AllowHDRSetting);

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());
			Setting->AddEditCondition(MakeShared<FWhenCondition>(
				[](const ULocalPlayer*, FGameSettingEditableState& InOutEditState)
				{
					// TODO: Query HDR status of the game viewport and call RefreshEditableState on this setting as necessary.
					if (!IsHDREnabled())
					{
						InOutEditState.Disable(LOCTEXT("HDRNeededForCalibration", "HDR 출력이 켜져 있어야 보정할 수 있습니다."));
					}
				}));

			Graphics->AddSetting(Setting);
		}
#endif
		//----------------------------------------------------------------------------------
#if !PLATFORM_PROVIDES_HDR_PAPER_WHITE && (PLATFORM_USES_FIXED_HDR_SETTING || PLATFORM_USES_DYNAMIC_HDR_SETTING)
		{
			UGameSettingValueScalarDynamic* Setting = NewObject<UGameSettingValueScalarDynamic>();
			Setting->SetDevName(TEXT("HDRPaperWhite"));
			Setting->SetDisplayName(LOCTEXT("HDRPaperWhite_Name", "HDR 흰색 밝기"));
			Setting->SetDescriptionRichText(LOCTEXT("HDRPaperWhite_Description", "HDR에서 흰색의 밝기를 조절합니다. 어두운 곳에서는 203니트가 알맞고, 밝은 곳에서는 더 높여 보세요."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetHDRPaperWhiteNits));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetHDRPaperWhiteNits));
			Setting->SetDefaultValue(203.);
			Setting->SetDisplayFormat(UGameSettingValueScalarDynamic::Raw);
			Setting->SetSourceRangeAndStep(TRange<double>(80., 480.), 1.);

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

			Graphics->AddSetting(Setting);
		}
#endif
		//----------------------------------------------------------------------------------
		{
			UDCLyraSettingAction_SafeZoneEditor* Setting = NewObject<UDCLyraSettingAction_SafeZoneEditor>();
			Setting->SetDevName(TEXT("SafeZone"));
			Setting->SetDisplayName(LOCTEXT("SafeZone_Name", "안전 영역"));
			Setting->SetDescriptionRichText(LOCTEXT("SafeZone_Description", "화면 가장자리에서 UI를 얼마나 띄울지 정합니다."));
			Setting->SetActionText(LOCTEXT("SafeZone_Action", "안전 영역 설정"));
			Setting->SetNamedAction(GameSettings_Action_EditSafeZone);

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());
			Setting->AddEditCondition(MakeShared<FWhenCondition>([](const ULocalPlayer*, FGameSettingEditableState& InOutEditState) {
				FDisplayMetrics Metrics;
				FSlateApplication::Get().GetCachedDisplayMetrics(Metrics);
				if (Metrics.TitleSafePaddingSize.Size() == 0)
				{
					InOutEditState.Kill(TEXT("Platform does not have any TitleSafePaddingSize configured in the display metrics."));
				}
			}));

			Graphics->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
	}


	// Graphics Quality
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* GraphicsQuality = NewObject<UGameSettingCollection>();
		GraphicsQuality->SetDevName(TEXT("GraphicsQuality"));
		GraphicsQuality->SetDisplayName(LOCTEXT("GraphicsQuality_Name", "그래픽 품질"));
		Screen->AddSetting(GraphicsQuality);

		UGameSetting* AutoSetQuality = nullptr;
		UGameSetting* GraphicsQualityPresets = nullptr;

		//----------------------------------------------------------------------------------
		{
			// Console-style device profile selection
			UGameSettingValueDiscreteDynamic* Setting = NewObject<UGameSettingValueDiscreteDynamic>();
			Setting->SetDevName(TEXT("DeviceProfileSuffix"));
			Setting->SetDisplayName(LOCTEXT("DeviceProfileSuffix_Name", "품질 프리셋"));
			Setting->SetDescriptionRichText(LOCTEXT("DeviceProfileSuffix_Description", "화질과 속도 중 무엇을 우선할지 고릅니다."));
			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetDesiredDeviceProfileQualitySuffix));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetDesiredDeviceProfileQualitySuffix));

			const UDCLyraPlatformSpecificRenderingSettings* PlatformSettings = UDCLyraPlatformSpecificRenderingSettings::Get();

			Setting->SetDefaultValueFromString(PlatformSettings->DefaultDeviceProfileSuffix);
			for (const FDCLyraQualityDeviceProfileVariant& Variant : PlatformSettings->UserFacingDeviceProfileOptions)
			{
				if (FPlatformMisc::GetMaxRefreshRate() >= Variant.MinRefreshRate)
				{
					Setting->AddDynamicOption(Variant.DeviceProfileSuffix, Variant.DisplayName);
				}
			}

			if (Setting->GetDynamicOptions().Num() > 1)
			{
				GraphicsQuality->AddSetting(Setting);
			}
		}

		//----------------------------------------------------------------------------------
		{
			// Mobile style frame rate selection
			UDCLyraSettingValueDiscrete_MobileFPSType* Setting = NewObject<UDCLyraSettingValueDiscrete_MobileFPSType>();
			MobileFPSType = Setting;

			Setting->SetDevName(TEXT("FrameRateLimit_Mobile"));
			Setting->SetDisplayName(LOCTEXT("FrameRateLimit_Mobile_Name", "최대 프레임"));
			Setting->SetDescriptionRichText(LOCTEXT("FrameRateLimit_Mobile_Description", "원하는 프레임을 고릅니다. 기기 성능에 맞게 조절하세요."));

			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::MobileStyle));

			GraphicsQuality->AddSetting(Setting);
		}

		//----------------------------------------------------------------------------------
		{
			UGameSettingAction* Setting = NewObject<UGameSettingAction>();
			Setting->SetDevName(TEXT("AutoSetQuality"));
			Setting->SetDisplayName(LOCTEXT("AutoSetQuality_Name", "품질 자동 설정"));
			Setting->SetDescriptionRichText(LOCTEXT("AutoSetQuality_Description", "PC 성능을 측정해 그래픽 품질을 자동으로 맞춥니다."));

			Setting->SetDoesActionDirtySettings(true);
			Setting->SetActionText(LOCTEXT("AutoSetQuality_Action", "자동 설정"));
			Setting->SetCustomAction([](ULocalPlayer* LocalPlayer)
			{
				const UDCLyraPlatformSpecificRenderingSettings* PlatformSettings = UDCLyraPlatformSpecificRenderingSettings::Get();
				if (PlatformSettings->FramePacingMode == EDCLyraFramePacingMode::MobileStyle)
				{
					UDCLyraSettingsLocal::Get()->ResetToMobileDeviceDefaults();
				}
				else
				{
					const UDCLocalPlayer* DCLocalPlayer = CastChecked<UDCLocalPlayer>(LocalPlayer);
					// We don't save state until users apply the settings.
					constexpr bool bImmediatelySaveState = false;
					DCLocalPlayer->GetLocalSettings()->RunAutoBenchmark(bImmediatelySaveState);
				}
			});

			Setting->AddEditCondition(MakeShared<FWhenCondition>([](const ULocalPlayer* LocalPlayer, FGameSettingEditableState& InOutEditState)
			{
				const UDCLyraPlatformSpecificRenderingSettings* PlatformSettings = UDCLyraPlatformSpecificRenderingSettings::Get();
				const bool bCanUseDueToMobile = (PlatformSettings->FramePacingMode == EDCLyraFramePacingMode::MobileStyle);

				const UDCLocalPlayer* DCLocalPlayer = CastChecked<UDCLocalPlayer>(LocalPlayer);
				const bool bCanBenchmark = DCLocalPlayer->GetLocalSettings()->CanRunAutoBenchmark();

				if (!bCanUseDueToMobile && !bCanBenchmark)
				{
					InOutEditState.Kill(TEXT("Auto quality not supported"));
				}
			}));

			if (MobileFPSType != nullptr)
			{
				MobileFPSType->AddEditDependency(Setting);
			}

			GraphicsQuality->AddSetting(Setting);

			AutoSetQuality = Setting;
		}
		//----------------------------------------------------------------------------------
		{
			UDCLyraSettingValueDiscrete_OverallQuality* Setting = NewObject<UDCLyraSettingValueDiscrete_OverallQuality>();
			Setting->SetDevName(TEXT("GraphicsQualityPresets"));
			Setting->SetDisplayName(LOCTEXT("GraphicsQualityPresets_Name", "품질 프리셋"));
			Setting->SetDescriptionRichText(LOCTEXT("GraphicsQualityPresets_Description", "여러 그래픽 옵션을 한 번에 바꿉니다. 몇 가지를 시험해 보고 PC 성능에 맞는 값을 고르세요."));

			Setting->AddEditDependency(AutoSetQuality);

			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::ConsoleStyle, EFramePacingEditCondition::DisableIf));

			if (MobileFPSType != nullptr)
			{
				Setting->AddEditDependency(MobileFPSType);
				MobileFPSType->AddEditDependency(Setting);
			}

			GraphicsQuality->AddSetting(Setting);

			GraphicsQualityPresets = Setting;
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueScalarDynamic* Setting = NewObject<UGameSettingValueScalarDynamic>();
			Setting->SetDevName(TEXT("ResolutionScale"));
			Setting->SetDisplayName(LOCTEXT("ResolutionScale_Name", "3D 해상도"));
			Setting->SetDescriptionRichText(LOCTEXT("ResolutionScale_Description", "게임 속 3D 화면을 그리는 해상도입니다. 메인 메뉴에는 영향이 없습니다. 낮추면 프레임이 크게 오를 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetResolutionScaleNormalized));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetResolutionScaleNormalized));
			Setting->SetDisplayFormat(UGameSettingValueScalarDynamic::ZeroToOnePercent);

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support 3D Resolution")));
			//@TODO: Add support for 3d res on mobile

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);
			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("GlobalIlluminationQuality"));
			Setting->SetDisplayName(LOCTEXT("GlobalIlluminationQuality_Name", "전역 조명"));
			Setting->SetDescriptionRichText(LOCTEXT("GlobalIlluminationQuality_Description", "반사되어 퍼지는 빛과 하늘 그림자의 품질입니다. '높음'부터는 더 정확한 레이 트레이싱을 사용해 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetGlobalIlluminationQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetGlobalIlluminationQuality));
			Setting->AddOption(0, LOCTEXT("VisualEffectQualityLow", "낮음"));
			Setting->AddOption(1, LOCTEXT("VisualEffectQualityMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("VisualEffectQualityHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("VisualEffectQualityEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support GlobalIlluminationQuality")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("Shadows"));
			Setting->SetDisplayName(LOCTEXT("Shadows_Name", "그림자"));
			Setting->SetDescriptionRichText(LOCTEXT("Shadows_Description", "그림자의 해상도와 표시 거리입니다. 높이면 입체감이 좋아지지만 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetShadowQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetShadowQuality));
			Setting->AddOption(0, LOCTEXT("ShadowLow", "끔"));
			Setting->AddOption(1, LOCTEXT("ShadowMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("ShadowHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("ShadowEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support Shadows")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("AntiAliasing"));
			Setting->SetDisplayName(LOCTEXT("AntiAliasing_Name", "안티앨리어싱"));
			Setting->SetDescriptionRichText(LOCTEXT("AntiAliasing_Description", "물체 가장자리의 계단 현상을 줄입니다. 높이면 더 매끄러워지지만 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetAntiAliasingQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetAntiAliasingQuality));
			Setting->AddOption(0, LOCTEXT("AntiAliasingLow", "끔"));
			Setting->AddOption(1, LOCTEXT("AntiAliasingMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("AntiAliasingHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("AntiAliasingEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support Anti-Aliasing")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("ViewDistance"));
			Setting->SetDisplayName(LOCTEXT("ViewDistance_Name", "표시 거리"));
			Setting->SetDescriptionRichText(LOCTEXT("ViewDistance_Description", "먼 물체를 어디까지 그릴지 정합니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetViewDistanceQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetViewDistanceQuality));
			Setting->AddOption(0, LOCTEXT("ViewDistanceNear", "가까이"));
			Setting->AddOption(1, LOCTEXT("ViewDistanceMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("ViewDistanceFar", "멀리"));
			Setting->AddOption(3, LOCTEXT("ViewDistanceEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support View Distance")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("TextureQuality"));
			Setting->SetDisplayName(LOCTEXT("TextureQuality_Name", "텍스처"));

			Setting->SetDescriptionRichText(LOCTEXT("TextureQuality_Description", "텍스처의 해상도입니다. 높이면 물체가 더 세밀해지지만 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetTextureQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetTextureQuality));
			Setting->AddOption(0, LOCTEXT("TextureQualityLow", "낮음"));
			Setting->AddOption(1, LOCTEXT("TextureQualityMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("TextureQualityHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("TextureQualityEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support Texture quality")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("VisualEffectQuality"));
			Setting->SetDisplayName(LOCTEXT("VisualEffectQuality_Name", "이펙트"));
			Setting->SetDescriptionRichText(LOCTEXT("VisualEffectQuality_Description", "시각 효과와 조명의 품질입니다. 높이면 효과가 좋아지지만 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetVisualEffectQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetVisualEffectQuality));
			Setting->AddOption(0, LOCTEXT("VisualEffectQualityLow", "낮음"));
			Setting->AddOption(1, LOCTEXT("VisualEffectQualityMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("VisualEffectQualityHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("VisualEffectQualityEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support VisualEffectQuality")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("ReflectionQuality"));
			Setting->SetDisplayName(LOCTEXT("ReflectionQuality_Name", "반사"));
			Setting->SetDescriptionRichText(LOCTEXT("ReflectionQuality_Description", "반사의 해상도와 정확도입니다. '높음'부터는 더 정확한 레이 트레이싱을 사용해 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetReflectionQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetReflectionQuality));
			Setting->AddOption(0, LOCTEXT("VisualEffectQualityLow", "낮음"));
			Setting->AddOption(1, LOCTEXT("VisualEffectQualityMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("VisualEffectQualityHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("VisualEffectQualityEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support ReflectionQuality")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("PostProcessingQuality"));
			Setting->SetDisplayName(LOCTEXT("PostProcessingQuality_Name", "후처리"));
			Setting->SetDescriptionRichText(LOCTEXT("PostProcessingQuality_Description", "모션 블러, 피사계 심도, 블룸 같은 화면 효과의 품질입니다. 높이면 효과가 좋아지지만 프레임이 낮아질 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetPostProcessingQuality));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetPostProcessingQuality));
			Setting->AddOption(0, LOCTEXT("PostProcessingQualityLow", "낮음"));
			Setting->AddOption(1, LOCTEXT("PostProcessingQualityMedium", "보통"));
			Setting->AddOption(2, LOCTEXT("PostProcessingQualityHigh", "높음"));
			Setting->AddOption(3, LOCTEXT("PostProcessingQualityEpic", "최고"));

			Setting->AddEditDependency(AutoSetQuality);
			Setting->AddEditDependency(GraphicsQualityPresets);
			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_VideoQuality>(TEXT("Platform does not support PostProcessingQuality")));

			// When this setting changes, it can GraphicsQualityPresets to be set to custom, or a particular preset.
			GraphicsQualityPresets->AddEditDependency(Setting);

			GraphicsQuality->AddSetting(Setting);
		}

	}

	// Advanced Graphics
	////////////////////////////////////////////////////////////////////////////////////
	{
		UGameSettingCollection* AdvancedGraphics = NewObject<UGameSettingCollection>();
		AdvancedGraphics->SetDevName(TEXT("AdvancedGraphics"));
		AdvancedGraphics->SetDisplayName(LOCTEXT("AdvancedGraphics_Name", "고급 그래픽"));
		Screen->AddSetting(AdvancedGraphics);

		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("VerticalSync"));
			Setting->SetDisplayName(LOCTEXT("VerticalSync_Name", "수직 동기화"));
			Setting->SetDescriptionRichText(LOCTEXT("VerticalSync_Description", "켜면 화면이 가로로 찢어져 보이는 현상을 없앱니다. 끄면 프레임이 높아지고 입력 반응이 빨라지지만 화면이 찢어져 보일 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(IsVSyncEnabled));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetVSyncEnabled));
			Setting->SetDefaultValue(false);

			Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::DesktopStyle));

			Setting->AddEditDependency(WindowModeSetting);
			Setting->AddEditCondition(MakeShared<FWhenCondition>([WindowModeSetting](const ULocalPlayer*, FGameSettingEditableState& InOutEditState) {
				if (WindowModeSetting->GetValue<EWindowMode::Type>() != EWindowMode::Fullscreen)
				{
					InOutEditState.Disable(LOCTEXT("FullscreenNeededForVSync", "창 모드가 '전체 화면'일 때만 사용할 수 있습니다."));
				}
			}));

			AdvancedGraphics->AddSetting(Setting);
		}
	}

	return Screen;
}

void AddDynamicResolutionOptions(UGameSettingValueDiscreteDynamic_Number* Setting)
{
	const FText FPSFormat = LOCTEXT("FPSFormat", "{0} FPS");
	for (int32 Rate : GetDefault<UDCLyraPerformanceSettings>()->DesktopFrameRateLimits)
	{
		Setting->AddOption((float)Rate, FText::Format(FPSFormat, Rate));
	}
	Setting->AddOption(0.0f, LOCTEXT("OFF", "끔"));
}

void AddFrameRateOptions(UGameSettingValueDiscreteDynamic_Number* Setting)
{
	const FText FPSFormat = LOCTEXT("FPSFormat", "{0} FPS");
	for (int32 Rate : GetDefault<UDCLyraPerformanceSettings>()->DesktopFrameRateLimits)
	{
		Setting->AddOption((float)Rate, FText::Format(FPSFormat, Rate));
	}
	Setting->AddOption(0.0f, LOCTEXT("UnlimitedFPS", "제한 없음"));
}

void UDCLyraGameSettingRegistry::InitializeVideoSettings_FrameRates(UGameSettingCollection* Screen, UDCLocalPlayer* InLocalPlayer)
{
	//----------------------------------------------------------------------------------
	{
		UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
		Setting->SetDevName(TEXT("FrameRateLimit_OnBattery"));
		Setting->SetDisplayName(LOCTEXT("FrameRateLimit_OnBattery_Name", "최대 프레임 (배터리 사용 중)"));
		Setting->SetDescriptionRichText(LOCTEXT("FrameRateLimit_OnBattery_Description", "배터리로 실행할 때의 최대 프레임입니다. 낮추면 프레임이 안정되고 배터리를 아낍니다. 높은 프레임을 원하면 수직 동기화를 꺼야 할 수 있습니다."));

		Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetFrameRateLimit_OnBattery));
		Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetFrameRateLimit_OnBattery));
		Setting->SetDefaultValue(GetDefault<UDCLyraSettingsLocal>()->GetFrameRateLimit_OnBattery());

		Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::DesktopStyle));
		//@TODO: Hide if this device doesn't have a battery (no API for this right now)

		AddFrameRateOptions(Setting);

		Screen->AddSetting(Setting);
	}
	//----------------------------------------------------------------------------------
	{
		UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
		Setting->SetDevName(TEXT("FrameRateLimit_InMenu"));
		Setting->SetDisplayName(LOCTEXT("FrameRateLimit_InMenu_Name", "최대 프레임 (메뉴)"));
		Setting->SetDescriptionRichText(LOCTEXT("FrameRateLimit_InMenu_Description", "메뉴 화면의 최대 프레임입니다. 높은 프레임을 원하면 수직 동기화를 꺼야 할 수 있습니다."));

		Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetFrameRateLimit_InMenu));
		Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetFrameRateLimit_InMenu));
		Setting->SetDefaultValue(GetDefault<UDCLyraSettingsLocal>()->GetFrameRateLimit_InMenu());
		Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::DesktopStyle));

		AddFrameRateOptions(Setting);

		Screen->AddSetting(Setting);
	}
	//----------------------------------------------------------------------------------
	{
		UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
		Setting->SetDevName(TEXT("FrameRateLimit_WhenBackgrounded"));
		Setting->SetDisplayName(LOCTEXT("FrameRateLimit_WhenBackgrounded_Name", "최대 프레임 (백그라운드)"));
		Setting->SetDescriptionRichText(LOCTEXT("FrameRateLimit_WhenBackgrounded_Description", "다른 창을 사용하는 동안의 최대 프레임입니다. 높은 프레임을 원하면 수직 동기화를 꺼야 할 수 있습니다."));

		Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetFrameRateLimit_WhenBackgrounded));
		Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetFrameRateLimit_WhenBackgrounded));
		Setting->SetDefaultValue(GetDefault<UDCLyraSettingsLocal>()->GetFrameRateLimit_WhenBackgrounded());
		Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::DesktopStyle));

		AddFrameRateOptions(Setting);

		Screen->AddSetting(Setting);
	}
	//----------------------------------------------------------------------------------
	{
		UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
		Setting->SetDevName(TEXT("FrameRateLimit_Always"));
		Setting->SetDisplayName(LOCTEXT("FrameRateLimit_Always_Name", "최대 프레임"));
		Setting->SetDescriptionRichText(LOCTEXT("FrameRateLimit_Always_Description", "게임의 최대 프레임입니다. 낮추면 프레임이 안정되고, 높이면 고성능 PC에서 더 부드럽습니다. 높은 프레임을 원하면 수직 동기화를 꺼야 할 수 있습니다."));

		Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetFrameRateLimit_Always));
		Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetFrameRateLimit_Always));
		Setting->SetDefaultValue(GetDefault<UDCLyraSettingsLocal>()->GetFrameRateLimit_Always());
		Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_FramePacingMode>(EDCLyraFramePacingMode::DesktopStyle));

		AddFrameRateOptions(Setting);

		Screen->AddSetting(Setting);
	}

	{
		UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
		Setting->SetDevName(TEXT("DynamicResolution"));
		Setting->SetDisplayName(LOCTEXT("DynamicResolution_Name", "동적 해상도"));
		Setting->SetDescriptionRichText(LOCTEXT("DynamicResolution_Description", "목표 프레임을 유지하도록 내부 해상도를 자동으로 조절합니다."));

		Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetDynamicResolutionFrameRateTarget));
		Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetDynamicResolutionFrameRateTarget));
		Setting->SetDefaultValue(0.0f);
		Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_DynamicResolution>(EDCLyraFramePacingMode::DesktopStyle));
		Setting->AddEditCondition(FWhenPlatformHasTrait::KillIfMissing(TAG_Platform_Trait_SupportsCustomDynamicResolution, TEXT("Platform does not support dynamic resolution settings.")));

		AddDynamicResolutionOptions(Setting);

		Screen->AddSetting(Setting);
	}
}

#undef LOCTEXT_NAMESPACE
