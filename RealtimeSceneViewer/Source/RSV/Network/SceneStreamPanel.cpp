#include <RSV/Network/SceneStreamPanel.h>
#include <RSV/ImGui/imgui.h>
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <utility>

namespace
{
	std::string FormatBytesLabel(std::uint64_t bytes)
	{
		std::ostringstream stream;

		if (bytes >= 1024ull * 1024ull)
		{
			stream << std::fixed << std::setprecision(2) << (static_cast<double>(bytes) / (1024.0 * 1024.0)) << " MB";
		}
		else if (bytes >= 1024ull)
		{
			stream << std::fixed << std::setprecision(1) << (static_cast<double>(bytes) / 1024.0) << " KB";
		}
		else
		{
			stream << bytes << " B";
		}

		return stream.str();
	}
}

rsv::SceneStreamPanel::SceneStreamPanel(TextureLoader& textureLoader, std::string host, std::uint16_t port, ui32 sceneCount) :
	AUIElement("Scenes"),
	m_textureLoader(textureLoader),
	m_host(std::move(host)),
	m_port(port),
	m_portInput(static_cast<int>(port)),
	m_sceneCount(std::clamp<ui32>(sceneCount, 1u, MaxSceneCount))
{
	if (m_host.empty())
	{
		m_host = "127.0.0.1";
	}

	const std::size_t length = std::min(m_host.size(), sizeof(m_hostBuffer) - 1);
	std::memcpy(m_hostBuffer, m_host.data(), length);
	m_hostBuffer[length] = '\0';

	//Threading the loading of the thumbnails when the scene panel is created
	//Since images can take a while to load
	//Though, if images arent valid, default to no image
	for (ui32 sceneId = 0; sceneId < m_sceneCount; ++sceneId)
	{
		//Names are hardcoded since the images are static anyway
		std::string filePath = "Assets/Thumbnails/thumbnail" + std::to_string(sceneId + 1) + ".png";
		m_textureLoader.LoadImageAsTextureAsync(filePath, [this, alive = m_isAlive, sceneId](std::shared_ptr<Texture> texture)
		{
			if (!(*alive) || sceneId >= m_sceneCount)
			{
				return;
			}
			m_slots[sceneId].sceneThumbnail = std::move(texture);
		});
	}
}

rsv::SceneStreamPanel::~SceneStreamPanel()
{
	*m_isAlive = false;
	m_client.Disconnect();
}

void rsv::SceneStreamPanel::SetSceneReadyCallback(SceneReadyCallback callback)
{
	m_onSceneReady = std::move(callback);
}

void rsv::SceneStreamPanel::SetSceneUnloadedCallback(SceneUnloadedCallback callback)
{
	m_onSceneUnloaded = std::move(callback);
}

void rsv::SceneStreamPanel::Render()
{
	PumpFinishedScenes();
	RefreshSlotProgress();
	MaintainRequests();

	//VIEW ALL waits for all 5 scenes, so anything the user unloaded while it is active gets
	//scheduled again instead of keeping the summarized bar stuck below 100%.
	if (m_viewAll)
	{
		RequestMissingSlots();
	}

	ImGui::SetNextWindowSize(ImVec2(560.0f, 620.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSizeConstraints(ImVec2(540.0f, 220.0f), ImVec2(FLT_MAX, FLT_MAX));
	ImGui::Begin("Scenes");

	RenderConnectionRow();
	ImGui::Separator();

	if (ImGui::Button("Load all"))
	{
		RequestMissingSlots();
	}

	ImGui::SameLine();
	if (ImGui::Button("VIEW ALL!"))
	{
		m_viewAll = true;
		RequestMissingSlots();
	}

	ImGui::SameLine();
	if (ImGui::Button("Unload all"))
	{
		for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
		{
			UnloadSlot(sceneId);
		}
	}

	ImGui::SameLine();
	if (m_viewAll)
	{
		ImGui::TextUnformatted("Viewing all scenes");
	}
	else
	{
		ImGui::Text("Viewing Scene %d", m_selectedScene + 1);
	}

	ImGui::Separator();

	ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		RenderSceneRow(sceneId);
	}
	ImGui::PopStyleColor();

	ImGui::End();
}

rsv::NetworkClient& rsv::SceneStreamPanel::GetClient() noexcept
{
	return m_client;
}

const rsv::NetworkClient& rsv::SceneStreamPanel::GetClient() const noexcept
{
	return m_client;
}

void rsv::SceneStreamPanel::RequestAllScenes()
{
	RequestMissingSlots();
}

int rsv::SceneStreamPanel::GetSelectedScene() const noexcept
{
	return m_selectedScene;
}

bool rsv::SceneStreamPanel::IsViewingAll() const noexcept
{
	return m_viewAll;
}

bool rsv::SceneStreamPanel::IsSceneLoaded(ui32 sceneId) const noexcept
{
	return sceneId < m_sceneCount && m_slots[sceneId].status == SlotStatus::Loaded;
}

bool rsv::SceneStreamPanel::IsSceneLoading(ui32 sceneId) const noexcept
{
	return sceneId < m_sceneCount && m_slots[sceneId].status == SlotStatus::Loading;
}

rsv::ui32 rsv::SceneStreamPanel::GetLoadedSceneCount() const noexcept
{
	ui32 loaded = 0;

	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		if (m_slots[sceneId].status == SlotStatus::Loaded)
		{
			loaded++;
		}
	}

	return loaded;
}

rsv::f32 rsv::SceneStreamPanel::GetSceneProgress(ui32 sceneId) const noexcept
{
	return GetSceneProgressRatio(sceneId);
}

rsv::f32 rsv::SceneStreamPanel::GetOverallProgress() const noexcept
{
	if (m_sceneCount == 0)
	{
		return 1.0f;
	}

	f32 total = 0.0f;

	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		total += GetSceneProgressRatio(sceneId);
	}

	return total / static_cast<f32>(m_sceneCount);
}

bool rsv::SceneStreamPanel::IsViewAllReady() const noexcept
{
	//Every slot has to finish so the five scenes pop in together. Unloaded slots are re-requested
	//while VIEW ALL is active, they count as not ready until their download completed.
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		if (m_slots[sceneId].status != SlotStatus::Loaded)
		{
			return false;
		}
	}

	return true;
}

void rsv::SceneStreamPanel::RenderConnectionRow()
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("Server");
	ImGui::SameLine();

	ImGui::SetNextItemWidth(150.0f);
	ImGui::InputText("##server", m_hostBuffer, sizeof m_hostBuffer);
	ImGui::SameLine();

	ImGui::SetNextItemWidth(70.0f);
	ImGui::InputInt("##port", &m_portInput, 0, 0);
	ImGui::SameLine();

	const ConnectionState state = m_client.GetConnectionState();

	if (state == ConnectionState::Connected)
	{
		if (ImGui::Button("Disconnect"))
		{
			m_client.Disconnect();
		}
	}
	else if (ImGui::Button("Connect"))
	{
		ApplyHostInput();
		m_client.Connect(m_host, m_port);
	}

	ImGui::SameLine();
	ImGui::TextUnformatted(ConnectionStateName(state));

	ImGui::TextWrapped("%s", m_client.GetStatusMessage().c_str());
}

void rsv::SceneStreamPanel::RenderSceneRow(ui32 sceneId)
{
	const SceneSlot& slot = m_slots[sceneId];
	const bool isActive = !m_viewAll && m_selectedScene == static_cast<int>(sceneId);
	const f32 progress = GetSceneProgressRatio(sceneId);

	const char* statusText = "Unloaded";

	if (slot.status == SlotStatus::Loading)
	{
		statusText = "Loading";
	}
	else if (slot.status == SlotStatus::Loaded)
	{
		statusText = "Loaded";
	}

	ImGui::PushID(static_cast<int>(sceneId));

	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 6.0f));

	if (ImGui::BeginChild("##slot", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_Borders))
	{
		RenderScenePreview(sceneId);
		ImGui::SameLine();

		ImGui::BeginGroup();

		ImGui::Text("Scene %u", sceneId + 1);
		ImGui::SameLine();

		if (isActive)
		{
			ImGui::TextUnformatted("[VIEWING]");
			ImGui::SameLine();
		}

		ImGui::TextUnformatted(statusText);

		if (slot.status == SlotStatus::Loaded)
		{
			ImGui::SameLine();
			ImGui::Text("- %u models, %s", slot.modelCount, FormatBytesLabel(slot.totalBytes).c_str());
		}

		char percentText[32];
		std::snprintf(percentText, sizeof percentText, "%.0f%%", progress * 100.0f);

		ImGui::ProgressBar(progress, ImVec2(-FLT_MIN, 16.0f), percentText);

		if (slot.status == SlotStatus::Unloaded)
		{
			//Button colors for diff button states
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.75f, 0.15f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.2f, 1.0f, 0.2f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.10f, 0.6f, 0.10f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.0f, 0.0f, 0.0f, 1.0f));

			if (ImGui::Button("Load"))
			{
				RequestSlot(sceneId);
			}

			ImGui::PopStyleColor(4);
		}
		else
		{
			//BG color for X button
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.15f, 0.15f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 0.2f, 0.2f, 1.0f));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.1f, 0.10f, 1.0f));

			if (ImGui::Button("X"))
			{
				UnloadSlot(sceneId);
			}

			ImGui::PopStyleColor(4);
		}

		ImGui::SameLine();

		if (ImGui::Button("Select / View Scene"))
		{
			SelectSlot(sceneId);
		}

		if (ImGui::IsItemHovered() && slot.status != SlotStatus::Unloaded)
		{
			ImGui::SetTooltip("Unload scene %u", sceneId + 1);
		}

		ImGui::EndGroup();
	}

	ImGui::EndChild();
	ImGui::PopStyleVar(2);
	ImGui::PopID();
}

void rsv::SceneStreamPanel::RenderScenePreview(ui32 sceneId)
{
	const SceneSlot& slot = m_slots[sceneId];

	//Bool to keep track of which scene is selected, for highlighting purposes
	const bool isSelected = m_viewAll ? (slot.status != SlotStatus::Unloaded) : (m_selectedScene == static_cast<int>(sceneId));

	const ImVec2 size{ 192.0f, 108.0f };
	const ImVec2 minimum = ImGui::GetCursorScreenPos();
	const ImVec2 maximum{ minimum.x + size.x, minimum.y + size.y };

	//Reserves the layout box and doubles as the "click the slot to view it" target.
	if (ImGui::InvisibleButton("##preview", size))
	{
		SelectSlot(sceneId);
	}

	//Check if the scene is being hovered over
	const bool hovered = ImGui::IsItemHovered();
	if (hovered)
	{
		ImGui::SetTooltip("View Scene %u on its own", sceneId + 1);
	}

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	
	//Make sure the scene thumbnail exists first before loading it
	if (slot.sceneThumbnail && slot.sceneThumbnail->IsValid())
	{
		//Draw thumbnail
		drawList->AddImageRounded
		(
			(ImTextureID)(intptr_t)slot.sceneThumbnail->GetID(),
			minimum,			//Screen pos min
			maximum,			//Screen pos max
			ImVec2(0.0f, 0.0f), //UV min
			ImVec2(1.0f, 1.0f),	//UV max
			IM_COL32_WHITE,		//Tint
			10.0f				//Corner rounding
		);
	}
	//Else, if the scene does not have a thumbnail to render
	else
	{
		drawList->AddRectFilled(minimum, maximum, ImGui::GetColorU32(ImGuiCol_FrameBg), 10.0f);
	}

	//Label to place on top of the button
	char label[32];
	std::snprintf(label, sizeof label, "Scene %u", sceneId + 1);

	const ImVec2 labelSize = ImGui::CalcTextSize(label);
	drawList->AddText(
		ImVec2(minimum.x + (size.x - labelSize.x) * 0.5f, minimum.y + 10.0f),
		ImGui::GetColorU32(ImGuiCol_Text),
		label);

	const char* caption = slot.status == SlotStatus::Loaded
		? "READY"
		: (slot.status == SlotStatus::Loading ? "LOADING" : "UNLOADED");

	const ImVec2 captionSize = ImGui::CalcTextSize(caption);
	drawList->AddText(
		ImVec2(minimum.x + (size.x - captionSize.x) * 0.5f, maximum.y - captionSize.y - 8.0f),
		ImGui::GetColorU32(ImGuiCol_Text),
		caption);

	//Make the image/background appear a bit colored if its highlighted over
	if (hovered)
	{
		ImU32 bgTintColor = ImGui::IsItemActive()
			? IM_COL32(48, 197, 255, 90)
			: IM_COL32(48, 197, 255, 50);
		drawList->AddRectFilled(minimum, maximum, bgTintColor, 10.0f);
	}

	//Highlighted if hovered or selected
	if (hovered || isSelected)
	{
		drawList->AddRect(minimum, maximum, IM_COL32(48, 197, 255, 255), 10.0f, 0, 2.0f);
	}
	else
	{
		drawList->AddRect(minimum, maximum, ImGui::GetColorU32(ImGuiCol_Border), 10.0f);
	}
}

void rsv::SceneStreamPanel::RequestSlot(ui32 sceneId)
{
	if (sceneId >= m_sceneCount)
	{
		return;
	}

	SceneSlot& slot = m_slots[sceneId];
	slot.status = SlotStatus::Loading;
	slot.progress = 0.0f;
	slot.modelCount = 0;
	slot.totalBytes = 0;

	//Nothing downloads until the user asks for it: the first Load click also connects.
	EnsureConnected();

	//When the client is down the slot stays pending and MaintainRequests() sends it after the
	//reconnect instead of dropping the user's request.
	if (IsConnected())
	{
		m_client.RequestScene(sceneId);
		slot.progress = m_client.GetSceneProgress(sceneId);
	}
}

void rsv::SceneStreamPanel::RequestMissingSlots()
{
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		if (m_slots[sceneId].status == SlotStatus::Unloaded)
		{
			RequestSlot(sceneId);
		}
	}
}

void rsv::SceneStreamPanel::UnloadSlot(ui32 sceneId)
{
	if (sceneId >= m_sceneCount)
	{
		return;
	}

	m_client.CancelAndUnloadScene(sceneId);

	SceneSlot& slot = m_slots[sceneId];
	slot.status = SlotStatus::Unloaded;
	slot.progress = 0.0f;
	slot.modelCount = 0;
	slot.totalBytes = 0;

	//Set back to -1 so no scene is highlighted in UI
	if (m_selectedScene == static_cast<int>(sceneId))
	{
		m_selectedScene = -1;
	}

	//Lets the renderer destroy the mesh buffers that belong to this scene.
	if (m_onSceneUnloaded)
	{
		m_onSceneUnloaded(sceneId);
	}
}

void rsv::SceneStreamPanel::SelectSlot(ui32 sceneId)
{
	if (sceneId >= m_sceneCount)
	{
		return;
	}

	m_viewAll = false;
	m_selectedScene = static_cast<int>(sceneId);

	if (m_slots[sceneId].status == SlotStatus::Unloaded)
	{
		RequestSlot(sceneId);
	}
}

void rsv::SceneStreamPanel::PumpFinishedScenes()
{
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		SceneSlot& slot = m_slots[sceneId];

		if (slot.status == SlotStatus::Loaded || !m_client.IsSceneDownloaded(sceneId))
		{
			continue;
		}

		if (slot.status == SlotStatus::Unloaded)
		{
			//A stream that completed right as the user unloaded the slot, drop it so the slot
			//stays unloaded instead of popping back with meshes nobody asked for.
			m_client.ConsumeDownloadedScene(sceneId);
			continue;
		}

		slot.progress = 1.0f;

		//Without a consumer the scene stays inside the client, the slot still reports it as ready.
		if (!m_onSceneReady)
		{
			slot.status = SlotStatus::Loaded;
			continue;
		}

		std::optional<DownloadedScene> scene = m_client.ConsumeDownloadedScene(sceneId);
		if (!scene)
		{
			continue;
		}

		slot.modelCount = static_cast<ui32>(scene->models.size());
		slot.totalBytes = scene->totalBytes;
		slot.status = SlotStatus::Loaded;

		m_onSceneReady(std::move(*scene));
	}
}

void rsv::SceneStreamPanel::RefreshSlotProgress()
{
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		SceneSlot& slot = m_slots[sceneId];

		if (slot.status == SlotStatus::Loading)
		{
			slot.progress = m_client.GetSceneProgress(sceneId);
		}
	}
}

void rsv::SceneStreamPanel::MaintainRequests()
{
	if (!IsConnected())
	{
		return;
	}

	const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
	if (now - m_lastRequestAttempt < std::chrono::milliseconds{ 1500 })
	{
		return;
	}

	bool needsRequest = false;
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		if (m_slots[sceneId].status == SlotStatus::Loading && !m_client.IsSceneActive(sceneId))
		{
			needsRequest = true;
			break;
		}
	}

	if (!needsRequest)
	{
		return;
	}

	m_lastRequestAttempt = now;

	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		if (m_slots[sceneId].status == SlotStatus::Loading && !m_client.IsSceneActive(sceneId))
		{
			m_client.RequestScene(sceneId);
		}
	}
}

void rsv::SceneStreamPanel::ApplyHostInput()
{
	m_host = m_hostBuffer[0] != '\0' ? std::string{ m_hostBuffer } : std::string{ "127.0.0.1" };

	m_portInput = std::clamp(m_portInput, 1, 65535);
	m_port = static_cast<std::uint16_t>(m_portInput);
}

bool rsv::SceneStreamPanel::IsConnected() const noexcept
{
	return m_client.GetConnectionState() == ConnectionState::Connected;
}

bool rsv::SceneStreamPanel::EnsureConnected()
{
	if (IsConnected())
	{
		return true;
	}

	//A reconnect is already in flight, waiting for it is cheaper than restarting the client.
	if (m_client.GetConnectionState() == ConnectionState::Reconnecting)
	{
		return false;
	}

	ApplyHostInput();
	return m_client.Connect(m_host, m_port);
}

rsv::f32 rsv::SceneStreamPanel::GetSceneProgressRatio(ui32 sceneId) const noexcept
{
	if (sceneId >= m_sceneCount)
	{
		return 0.0f;
	}

	const SceneSlot& slot = m_slots[sceneId];

	switch (slot.status)
	{
		case SlotStatus::Loaded: return 1.0f;
		case SlotStatus::Loading: return slot.progress;
		default: return 0.0f;
	}
}
