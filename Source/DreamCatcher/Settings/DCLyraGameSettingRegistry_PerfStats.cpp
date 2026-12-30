// Copyright Epic Games, Inc. All Rights Reserved.
#include "Settings/CustomSettings/DCLyraSettingValueDiscrete_PerfStat.h"
#include "EditCondition/WhenPlayingAsPrimaryPlayer.h"
#include "GameSettingCollection.h"
#include "GameSettingValueDiscreteDynamic.h"
#include "HAL/IConsoleManager.h"
#include "Settings/DCLyraGameSettingRegistry.h"
#include "Settings/DCLyraSettingsLocal.h"
#include "Performance/DCLyraPerformanceStatTypes.h"
#include "Player/DCLocalPlayer.h"
#include "RHI.h"

class UDCLocalPlayer;

#define LOCTEXT_NAMESPACE "Lyra"

static TAutoConsoleVariable<bool> CVarLatencyMarkersRequireNVIDIA(TEXT("Lyra.Settings.LatencyMarkersRequireNVIDIA"),
	true,
	TEXT("If true, then only allow latency markers to be enabled on NVIDIA hardware"),
	ECVF_Default);

// Checks if the current platform can even support latency stats (game, render, total, etc latency stats)
class FGameSettingEditCondition_LatencyStatsSupported final : public FGameSettingEditCondition
{
public:
	FGameSettingEditCondition_LatencyStatsSupported() = default;

	virtual void GatherEditState(const ULocalPlayer * InLocalPlayer, FGameSettingEditableState & InOutEditState) const override
	{
		if (!UDCLyraSettingsLocal::DoesPlatformSupportLatencyTrackingStats())
		{
			InOutEditState.Disable(LOCTEXT("PlatformDoesNotSupportLatencyStates", "이 기기에서는 지연 시간 통계를 지원하지 않습니다."));
		}
	}
};

// Checks if latency stats are currently enabled and listens for when that changes to correclt update the edit condition state
class FGameSettingEditCondition_LatencyStatsCurrentlyEnabled final : public FGameSettingEditCondition
{
public:
	FGameSettingEditCondition_LatencyStatsCurrentlyEnabled() = default;

	virtual ~FGameSettingEditCondition_LatencyStatsCurrentlyEnabled() override
	{
		if (!SettingChangedDelegate.IsValid())
		{
			return;
		}
		
		UDCLyraSettingsLocal* Settings = UDCLyraSettingsLocal::Get();
		if (!Settings)
		{
			return;
		}
		
		Settings->OnLatencyStatIndicatorSettingsChangedEvent().Remove(SettingChangedDelegate);
	}

private:
	
	virtual void Initialize(const ULocalPlayer* InLocalPlayer) override
	{
		// Bind to an event for when the settings are updated so that we can broadcast that we need
		// to be re-evaluated
		UDCLyraSettingsLocal* Settings = UDCLyraSettingsLocal::Get();
		if (!Settings)
		{
			return;
		}

		SettingChangedDelegate = Settings->OnLatencyStatIndicatorSettingsChangedEvent().AddSP(this->AsShared(), &FGameSettingEditCondition_LatencyStatsCurrentlyEnabled::BroadcastEditConditionChanged);
	}
	
	virtual void GatherEditState(const ULocalPlayer * InLocalPlayer, FGameSettingEditableState & InOutEditState) const override
	{
		const UDCLyraSettingsLocal* Settings = UDCLyraSettingsLocal::Get();
		if (!Settings)
		{
			return;
		}

		if (!Settings->GetEnableLatencyTrackingStats())
		{
			InOutEditState.Disable(LOCTEXT("LatencyMarkerRequireStatsEnabled", "지연 시간 통계를 먼저 켜야 합니다."));
		}	
	}
	
	FDelegateHandle SettingChangedDelegate;
};

// Checks if latency markers are supported on the current platform
class FGameSettingEditCondition_LatencyMarkersSupported final : public FGameSettingEditCondition
{
public:
	FGameSettingEditCondition_LatencyMarkersSupported() = default;

	virtual void GatherEditState(const ULocalPlayer * InLocalPlayer, FGameSettingEditableState & InOutEditState) const override
	{
		if (!UDCLyraSettingsLocal::DoesPlatformSupportLatencyMarkers())
		{
			InOutEditState.Disable(LOCTEXT("PlatformDoesNotSupportLatencyMarkers", "이 기기에서는 지연 시간 표시를 지원하지 않습니다."));
		}

		// Lyra is only going to use the "Reflex" plugin to track these latency stats, so restrict these settings to NVIDIA devices. 
		if (CVarLatencyMarkersRequireNVIDIA.GetValueOnAnyThread() && !IsRHIDeviceNVIDIA())
		{
			InOutEditState.Disable(LOCTEXT("InputLatencyMarkersRequiresNVIDIA", "지연 시간 표시는 NVIDIA 그래픽카드에서만 작동합니다."));
		}
	}
};

//////////////////////////////////////////////////////////////////////

void UDCLyraGameSettingRegistry::AddPerformanceStatPage(UGameSettingCollection* PerfStatsOuterCategory, UDCLocalPlayer* InLocalPlayer)
{
	//----------------------------------------------------------------------------------
	{
		static_assert((int32)EDCLyraDisplayablePerformanceStat::Count == 18, "Consider updating this function to deal with new performance stats");

		UGameSettingCollectionPage* StatsPage = NewObject<UGameSettingCollectionPage>();
		StatsPage->SetDevName(TEXT("PerfStatsPage"));
		StatsPage->SetDisplayName(LOCTEXT("PerfStatsPage_Name", "성능 정보"));
		StatsPage->SetDescriptionRichText(LOCTEXT("PerfStatsPage_Description", "화면에 표시할 성능 정보를 고릅니다."));
		StatsPage->SetNavigationText(LOCTEXT("PerfStatsPage_Navigation", "편집"));

		StatsPage->AddEditCondition(FWhenPlayingAsPrimaryPlayer::Get());

		PerfStatsOuterCategory->AddSetting(StatsPage);

		// Performance stats
		////////////////////////////////////////////////////////////////////////////////////
		{
			UGameSettingCollection* StatCategory_Performance = NewObject<UGameSettingCollection>();
			StatCategory_Performance->SetDevName(TEXT("StatCategory_Performance"));
			StatCategory_Performance->SetDisplayName(LOCTEXT("StatCategory_Performance_Name", "성능"));
			StatsPage->AddSetting(StatCategory_Performance);

			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::ClientFPS);
				Setting->SetDisplayName(LOCTEXT("PerfStat_ClientFPS", "프레임"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_ClientFPS", "초당 그리는 화면 수입니다. 높을수록 부드럽습니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::ServerFPS);
				Setting->SetDisplayName(LOCTEXT("PerfStat_ServerFPS", "서버 프레임"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_ServerFPS", "서버의 초당 처리 횟수입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::FrameTime);
				Setting->SetDisplayName(LOCTEXT("PerfStat_FrameTime", "프레임 시간"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_FrameTime", "화면 한 장을 만드는 데 걸린 전체 시간입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::IdleTime);
				Setting->SetDisplayName(LOCTEXT("PerfStat_IdleTime", "대기 시간"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_IdleTime", "프레임 간격을 맞추려고 기다린 시간입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::FrameTime_GameThread);
				Setting->SetDisplayName(LOCTEXT("PerfStat_FrameTime_GameThread", "CPU 게임 처리"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_FrameTime_GameThread", "게임 로직을 처리한 시간입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::FrameTime_RenderThread);
				Setting->SetDisplayName(LOCTEXT("PerfStat_FrameTime_RenderThread", "CPU 렌더링"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_FrameTime_RenderThread", "렌더링을 준비한 시간입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::FrameTime_RHIThread);
				Setting->SetDisplayName(LOCTEXT("PerfStat_FrameTime_RHIThread", "CPU 그래픽 명령"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_FrameTime_RHIThread", "그래픽 명령을 전달한 시간입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::FrameTime_GPU);
				Setting->SetDisplayName(LOCTEXT("PerfStat_FrameTime_GPU", "GPU 렌더링"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_FrameTime_GPU", "그래픽카드가 화면을 그린 시간입니다."));
				StatCategory_Performance->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
		}

		// Network stats
		////////////////////////////////////////////////////////////////////////////////////
		{
			UGameSettingCollection* StatCategory_Network = NewObject<UGameSettingCollection>();
			StatCategory_Network->SetDevName(TEXT("StatCategory_Network"));
			StatCategory_Network->SetDisplayName(LOCTEXT("StatCategory_Network_Name", "네트워크"));
			StatsPage->AddSetting(StatCategory_Network);

			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::Ping);
				Setting->SetDisplayName(LOCTEXT("PerfStat_Ping", "핑"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_Ping", "서버까지 신호가 다녀오는 시간입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::PacketLoss_Incoming);
				Setting->SetDisplayName(LOCTEXT("PerfStat_PacketLoss_Incoming", "받는 패킷 손실"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_PacketLoss_Incoming", "받는 중에 사라진 패킷의 비율입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::PacketLoss_Outgoing);
				Setting->SetDisplayName(LOCTEXT("PerfStat_PacketLoss_Outgoing", "보내는 패킷 손실"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_PacketLoss_Outgoing", "보내는 중에 사라진 패킷의 비율입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::PacketRate_Incoming);
				Setting->SetDisplayName(LOCTEXT("PerfStat_PacketRate_Incoming", "받는 패킷 수"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_PacketRate_Incoming", "1초에 받는 패킷 수입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::PacketRate_Outgoing);
				Setting->SetDisplayName(LOCTEXT("PerfStat_PacketRate_Outgoing", "보내는 패킷 수"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_PacketRate_Outgoing", "1초에 보내는 패킷 수입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::PacketSize_Incoming);
				Setting->SetDisplayName(LOCTEXT("PerfStat_PacketSize_Incoming", "받는 패킷 크기"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_PacketSize_Incoming", "최근 1초 동안 받은 패킷의 평균 크기(바이트)입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::PacketSize_Outgoing);
				Setting->SetDisplayName(LOCTEXT("PerfStat_PacketSize_Outgoing", "보내는 패킷 크기"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_PacketSize_Outgoing", "최근 1초 동안 보낸 패킷의 평균 크기(바이트)입니다."));
				StatCategory_Network->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
		}

		// Latency stats
		////////////////////////////////////////////////////////////////////////////////////
		{
			UGameSettingCollection* StatCategory_Latency = NewObject<UGameSettingCollection>();
			StatCategory_Latency->SetDevName(TEXT("StatCategory_Latency"));
			StatCategory_Latency->SetDisplayName(LOCTEXT("StatCategory_Latency_Name", "지연 시간"));
			StatsPage->AddSetting(StatCategory_Latency);

			//----------------------------------------------------------------------------------
			{
				UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
				Setting->SetDevName(TEXT("InputLatencyTrackingStats"));
				Setting->SetDisplayName(LOCTEXT("InputLatencyTrackingStats_Name", "지연 시간 통계 사용"));
				Setting->SetDescriptionRichText(LOCTEXT("InputLatencyTrackingStats_Description", "입력 지연 시간을 측정합니다."));

				Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetEnableLatencyTrackingStats));
				Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetEnableLatencyTrackingStats));

				// Set the default value to true if the platform supports latency tracking stats
				Setting->SetDefaultValue(UDCLyraSettingsLocal::DoesPlatformSupportLatencyTrackingStats());
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsSupported>());
				
				StatCategory_Latency->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UGameSettingValueDiscreteDynamic_Bool* Setting = NewObject<UGameSettingValueDiscreteDynamic_Bool>();
				Setting->SetDevName(TEXT("InputLatencyMarkers"));
				Setting->SetDisplayName(LOCTEXT("InputLatencyMarkers_Name", "지연 시간 표시 사용"));
				Setting->SetDescriptionRichText(LOCTEXT("InputLatencyMarkers_Description", "입력할 때 화면을 깜빡여 지연 시간을 측정할 수 있게 합니다."));

				Setting->SetDynamicGetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(GetEnableLatencyFlashIndicators));
				Setting->SetDynamicSetter(GET_LOCAL_SETTINGS_FUNCTION_PATH(SetEnableLatencyFlashIndicators));
				Setting->SetDefaultValue(false);

				// Latency markers require the stats to be supported and enabled
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsSupported>());
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsCurrentlyEnabled>());
				
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyMarkersSupported>());

				StatCategory_Latency->AddSetting(Setting);
			}
			
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::Latency_Total);
				Setting->SetDisplayName(LOCTEXT("PerfStat_Latency_Total", "전체 지연 시간"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_Latency_Total", "입력부터 화면에 나올 때까지의 전체 지연 시간입니다."));
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsSupported>());
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsCurrentlyEnabled>());
				StatCategory_Latency->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::Latency_Game);
				Setting->SetDisplayName(LOCTEXT("PerfStat_Latency_Game", "게임 지연 시간"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_Latency_Game", "게임 처리 시작부터 그래픽 드라이버 전달까지 걸린 시간입니다."));
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsSupported>());
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsCurrentlyEnabled>());
				StatCategory_Latency->AddSetting(Setting);
			}
			//----------------------------------------------------------------------------------
			{
				UDCLyraSettingValueDiscrete_PerfStat* Setting = NewObject<UDCLyraSettingValueDiscrete_PerfStat>();
				Setting->SetStat(EDCLyraDisplayablePerformanceStat::Latency_Render);
				Setting->SetDisplayName(LOCTEXT("PerfStat_Latency_Render", "렌더링 지연 시간"));
				Setting->SetDescriptionRichText(LOCTEXT("PerfStatDescription_Latency_Render", "렌더링 대기열에 들어간 뒤 GPU가 그리기를 마칠 때까지 걸린 시간입니다."));
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsSupported>());
				Setting->AddEditCondition(MakeShared<FGameSettingEditCondition_LatencyStatsCurrentlyEnabled>());
				StatCategory_Latency->AddSetting(Setting);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
