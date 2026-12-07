#include "Player/FPSLobbyPlayerController.h"

#include "Data/FPSClassDefinition.h"         // UFPSClassDefinition::DisplayName, Description
#include "Engine/World.h"                    // UWorld::GetAuthGameMode, GetGameState
#include "Game/FPSLobbyGameMode.h"           // AFPSLobbyGameMode::SelectClass
#include "GameFramework/GameStateBase.h"     // AGameStateBase::PlayerArray
#include "Player/FPSPlayerState.h"           // AFPSPlayerState::GetSelectedClass

#ifndef IMGUI_DISABLE
THIRD_PARTY_INCLUDES_START
#include <imgui.h>
THIRD_PARTY_INCLUDES_END
#endif

void AFPSLobbyPlayerController::Server_SelectClass_Implementation(const UFPSClassDefinition* ClassDefinition)
{
	if (AFPSLobbyGameMode* LobbyMode = GetWorld() ? GetWorld()->GetAuthGameMode<AFPSLobbyGameMode>() : nullptr)
		LobbyMode->SelectClass(this, ClassDefinition);
}

void AFPSLobbyPlayerController::DrawFrontend()
{
	DrawPartyWindow();
	DrawClassPicker();
}

void AFPSLobbyPlayerController::DrawPartyWindow()
{
#ifndef IMGUI_DISABLE
	const ImGuiIO& IO = ImGui::GetIO();
	const float Scale = GetUIScale();
	ImGui::SetNextWindowPos(ImVec2(IO.DisplaySize.x - 10.f * Scale, 10.f * Scale), ImGuiCond_Always, ImVec2(1.f, 0.f));
	ImGui::SetNextWindowSize(ImVec2(320.f * Scale, 0.f), ImGuiCond_Always);
	const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse
		| ImGuiWindowFlags_NoSavedSettings;

	if (ImGui::Begin("Party", nullptr, Flags))
	{
		const AGameStateBase* LobbyState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
		bool bEveryoneReady = LobbyState && !LobbyState->PlayerArray.IsEmpty();

		if (LobbyState)
		{
			for (const APlayerState* Member : LobbyState->PlayerArray)
			{
				const AFPSPlayerState* FPSMember = Cast<AFPSPlayerState>(Member);
				const UFPSClassDefinition* MemberClass = FPSMember ? FPSMember->GetSelectedClass() : nullptr;
				bEveryoneReady &= MemberClass != nullptr;

				ImGui::Text("%s%s", TCHAR_TO_UTF8(*Member->GetPlayerName()), Member == PlayerState ? "  (you)" : "");
				ImGui::SameLine(200.f * Scale);
				if (MemberClass)
					ImGui::TextUnformatted(TCHAR_TO_UTF8(*MemberClass->DisplayName.ToString()));
				else
					ImGui::TextDisabled("choosing...");
			}
		}

		ImGui::Separator();
		ImGui::TextDisabled(bEveryoneReady ? "Everyone is ready, starting..." : "Waiting for every member to pick a class.");
	}
	ImGui::End();
#endif
}

void AFPSLobbyPlayerController::DrawClassPicker()
{
#ifndef IMGUI_DISABLE
	const ImGuiIO& IO = ImGui::GetIO();
	const float Scale = GetUIScale();
	ImGui::SetNextWindowPos(ImVec2(IO.DisplaySize.x * 0.5f, IO.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse
		| ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings;

	if (ImGui::Begin("Choose your class", nullptr, Flags))
	{
		const AFPSPlayerState* MyState = GetPlayerState<AFPSPlayerState>();
		const UFPSClassDefinition* MyClass = MyState ? MyState->GetSelectedClass() : nullptr;

		for (int32 Index = 0; Index < SelectableClasses.Num(); ++Index)
		{
			const UFPSClassDefinition* Option = SelectableClasses[Index];
			if (!Option)
				continue;

			FString Label = Option->DisplayName.IsEmpty() ? GetNameSafe(Option) : Option->DisplayName.ToString();
			if (Option == MyClass)
				Label = FString::Printf(TEXT("> %s <"), *Label);   // our current pick

			if (Index > 0)
				ImGui::SameLine();
			ImGui::PushID(Index);
			if (ImGui::Button(TCHAR_TO_UTF8(*Label), ImVec2(160.f * Scale, 80.f * Scale)))
				Server_SelectClass(Option);
			if (ImGui::IsItemHovered() && !Option->Description.IsEmpty())
				ImGui::SetTooltip("%s", TCHAR_TO_UTF8(*Option->Description.ToString()));
			ImGui::PopID();
		}
	}
	ImGui::End();
#endif
}
