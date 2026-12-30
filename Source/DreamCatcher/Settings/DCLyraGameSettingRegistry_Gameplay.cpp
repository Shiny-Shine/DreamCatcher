// Copyright Epic Games, Inc. All Rights Reserved.
#include "Settings/DCLyraGameSettingRegistry.h"

#include "GameSettingCollection.h"
#include "EditCondition/WhenPlayingAsPrimaryPlayer.h"
#include "EditCondition/WhenPlatformHasTrait.h"
#include "Settings/CustomSettings/DCLyraSettingValueDiscrete_Language.h"
#include "Settings/DCLyraSettingsLocal.h"
#include "GameSettingValueDiscreteDynamic.h"
#include "Player/DCLocalPlayer.h"
#include "Replays/DCLyraReplaySubsystem.h"

#define LOCTEXT_NAMESPACE "Lyra"

UGameSettingCollection* UDCLyraGameSettingRegistry::InitializeGameplaySettings(UDCLocalPlayer* InLocalPlayer)
{
	UGameSettingCollection* Screen = NewObject<UGameSettingCollection>();
	Screen->SetDevName(TEXT("GameplayCollection"));
	Screen->SetDisplayName(LOCTEXT("GameplayCollection_Name", "게임"));
	Screen->Initialize(InLocalPlayer);

	{
		UGameSettingCollection* LanguageSubsection = NewObject<UGameSettingCollection>();
		LanguageSubsection->SetDevName(TEXT("LanguageCollection"));
		LanguageSubsection->SetDisplayName(LOCTEXT("LanguageCollection_Name", "언어"));
		Screen->AddSetting(LanguageSubsection);

		//----------------------------------------------------------------------------------
		{
			UDCLyraSettingValueDiscrete_Language* Setting = NewObject<UDCLyraSettingValueDiscrete_Language>();
			Setting->SetDevName(TEXT("Language"));
			Setting->SetDisplayName(LOCTEXT("LanguageSetting_Name", "언어"));
			Setting->SetDescriptionRichText(LOCTEXT("LanguageSetting_Description", "게임에서 사용할 언어입니다."));
			
#if WITH_EDITOR
			if (GIsEditor)
			{
				Setting->SetDescriptionRichText(LOCTEXT("LanguageSetting_WithEditor_Description", "게임에서 사용할 언어입니다.\n\n<text color=\"#ffff00\">주의: 에디터 플레이(PIE)에는 적용되지 않습니다. -game으로 실행하거나 에디터 환경설정의 PIE 언어를 바꿔 확인하세요.</>"));
			}
#endif
			
			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

			LanguageSubsection->AddSetting(Setting);
		}
		//----------------------------------------------------------------------------------
	}

	{
		UGameSettingCollection* ReplaySubsection = NewObject<UGameSettingCollection>();
		ReplaySubsection->SetDevName(TEXT("ReplayCollection"));
		ReplaySubsection->SetDisplayName(LOCTEXT("ReplayCollection_Name", "리플레이"));
		Screen->AddSetting(ReplaySubsection);

		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
			Setting->SetDevName(TEXT("RecordReplay"));
			Setting->SetDisplayName(LOCTEXT("RecordReplaySetting_Name", "리플레이 녹화"));
			Setting->SetDescriptionRichText(LOCTEXT("RecordReplaySetting_Description", "플레이를 자동으로 녹화합니다. 실험 기능이라 재생에 문제가 있을 수 있습니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(ShouldAutoRecordReplays));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetShouldAutoRecordReplays));
			Setting->SetDefaultValue(GetDefault<UDCLyraSettingsLocal>()->ShouldAutoRecordReplays());

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());
			Setting->AddEditCondition(FWhenPlatformHasTrait::KillIfMissing(UDCLyraReplaySubsystem::GetPlatformSupportTraitTag(), TEXT("Platform does not support saving replays")));
			Setting->AddEditCondition(HiddenInThisGame());

			ReplaySubsection->AddSetting(Setting);

		}
		//----------------------------------------------------------------------------------

		//----------------------------------------------------------------------------------
		{
			UGameSettingValueDiscreteDynamic_Number* Setting = NewObject<UGameSettingValueDiscreteDynamic_Number>();
			Setting->SetDevName(TEXT("KeepReplayLimit"));
			Setting->SetDisplayName(LOCTEXT("KeepReplayLimitSetting_Name", "리플레이 보관 개수"));
			Setting->SetDescriptionRichText(LOCTEXT("KeepReplayLimitSetting_Description", "보관할 리플레이 수입니다. 0이면 제한 없이 보관합니다."));

			Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetNumberOfReplaysToKeep));
			Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetNumberOfReplaysToKeep));
			Setting->SetDefaultValue(GetDefault<UDCLyraSettingsLocal>()->GetNumberOfReplaysToKeep());
			for (int32 Index = 0; Index <= 20; Index++)
			{
				Setting->AddOption(Index, FText::AsNumber(Index));
			}

			Setting->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());
			Setting->AddEditCondition(FWhenPlatformHasTrait::KillIfMissing(UDCLyraReplaySubsystem::GetPlatformSupportTraitTag(), TEXT("Platform does not support saving replays")));
			Setting->AddEditCondition(HiddenInThisGame());

			ReplaySubsection->AddSetting(Setting);

		}
		//----------------------------------------------------------------------------------
	}

	//----------------------------------------------------------------------------------
	{
		UGameSettingCollection* DLCSubsection = NewObject<UGameSettingCollection>();
		DLCSubsection->SetDevName(TEXT("DownloadableContentCollection"));
		DLCSubsection->SetDisplayName(LOCTEXT("DLCCollection_Name", "추가 콘텐츠"));
		Screen->AddSetting(DLCSubsection);

		AddDLCPage(DLCSubsection, InLocalPlayer);
	}
	//----------------------------------------------------------------------------------

	return Screen;
}

#undef LOCTEXT_NAMESPACE
