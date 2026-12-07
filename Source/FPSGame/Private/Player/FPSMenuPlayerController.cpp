#include "Player/FPSMenuPlayerController.h"

#include "Engine/GameInstance.h"           // UGameInstance::GetSubsystem
#include "Online/FPSSessionSubsystem.h"    // UFPSSessionSubsystem, FFPSPartyInfo

#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

UFPSSessionSubsystem* AFPSMenuPlayerController::GetSessionSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UFPSSessionSubsystem>() : nullptr;
}

void AFPSMenuPlayerController::DrawFrontend()
{
#ifndef IMGUI_DISABLE
	UFPSSessionSubsystem* Sessions = GetSessionSubsystem();
	if (!Sessions)
		return;
	const float Scale = GetUIScale();
	const ImGuiIO& IO = ImGui::GetIO();
	ImGui::SetNextWindowPos(ImVec2(IO.DisplaySize.x * 0.5f, IO.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse
		| ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings;

	if (ImGui::Begin("Main Menu", nullptr, Flags))
	{
		ImGui::BeginDisabled(Sessions->IsBusy());
		if (ImGui::Button("Create Party", ImVec2(240.f * Scale, 50.f * Scale)))
			Sessions->CreateParty(LobbyLevel, MaxPartySize);
		if (ImGui::Button("Join Party", ImVec2(240.f * Scale, 50.f * Scale)))
		{
			bShowJoinList = true;
			Sessions->FindParties();   // pressing it again refreshes the list
		}
		ImGui::EndDisabled();

		if (!Sessions->GetStatus().IsEmpty())
			ImGui::TextWrapped("%s", TCHAR_TO_UTF8(*Sessions->GetStatus()));

		if (bShowJoinList)
		{
			ImGui::SeparatorText("Parties");
			TArray<FFPSPartyInfo> Parties;
			Sessions->GetFoundParties(Parties);
			if (Parties.IsEmpty())
				ImGui::TextDisabled(Sessions->IsBusy() ? "Searching..." : "None found. Press Join Party to search again.");

			for (int32 Index = 0; Index < Parties.Num(); ++Index)
			{
				const FFPSPartyInfo& Party = Parties[Index];
				ImGui::PushID(Index);
				ImGui::BeginDisabled(Sessions->IsBusy() || Party.OpenSlots <= 0);
				if (ImGui::Button("Join"))
					Sessions->JoinParty(Index);
				ImGui::EndDisabled();
				ImGui::SameLine();
				ImGui::Text("%s   %d/%d   %d ms", TCHAR_TO_UTF8(*Party.HostName),
					Party.MaxPlayers - Party.OpenSlots, Party.MaxPlayers, Party.PingMs);
				ImGui::PopID();
			}
		}
	}
	ImGui::End();
#endif
}
