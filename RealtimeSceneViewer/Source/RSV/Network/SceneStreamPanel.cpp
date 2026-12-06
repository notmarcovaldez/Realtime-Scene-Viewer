#include <RSV/Network/SceneStreamPanel.h>
#include <RSV/ImGui/imgui.h>
#include <algorithm>
#include <cstring>
#include <utility>

rsv::SceneStreamPanel::SceneStreamPanel(std::string host, std::uint16_t port, ui32 sceneCount) :
	AUIElement("Scenes"),
	m_host(std::move(host)),
	m_port(port),
	m_portInput(static_cast<int>(port)),
	m_sceneCount(sceneCount)
{
	const std::size_t length = std::min(m_host.size(), sizeof(m_hostBuffer) - 1);
	std::memcpy(m_hostBuffer, m_host.data(), length);
	m_hostBuffer[length] = '\0';
}

rsv::SceneStreamPanel::~SceneStreamPanel()
{
	m_client.Disconnect();
}

void rsv::SceneStreamPanel::SetSceneReadyCallback(SceneReadyCallback callback)
{
	m_onSceneReady = std::move(callback);
}

void rsv::SceneStreamPanel::Render()
{
	PumpFinishedScenes();

	ImGui::Begin("Scenes");

	RenderConnectionRow();
	ImGui::Separator();

	const bool connected = IsConnected();

	ImGui::BeginDisabled(!connected);
	if (ImGui::Button("VIEW ALL!"))
	{
		for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
		{
			m_client.RequestScene(sceneId);
		}
	}

	ImGui::SameLine();
	if (ImGui::Button("Cancel and unload all"))
	{
		for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
		{
			m_client.CancelAndUnloadScene(sceneId);
		}
	}
	ImGui::EndDisabled();

	ImGui::Separator();

	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		RenderSceneRow(sceneId);
	}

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

	const ImVec4 color = state == ConnectionState::Connected
		? ImVec4{ 0.35f, 0.85f, 0.35f, 1.0f }
		: (state == ConnectionState::Reconnecting ? ImVec4{ 0.95f, 0.75f, 0.25f, 1.0f } : ImVec4{ 0.85f, 0.35f, 0.35f, 1.0f });

	ImGui::SameLine();
	ImGui::TextColored(color, "%s", ConnectionStateName(state));

	ImGui::TextWrapped("%s", m_client.GetStatusMessage().c_str());
}

void rsv::SceneStreamPanel::RenderSceneRow(ui32 sceneId)
{
	const f32 progress = m_client.GetSceneProgress(sceneId);
	const bool downloaded = m_client.IsSceneDownloaded(sceneId);
	const bool connected = IsConnected();

	ImGui::PushID(static_cast<int>(sceneId));

	ImGui::AlignTextToFramePadding();
	ImGui::Text("Scene %u", sceneId);
	ImGui::SameLine();

	ImGui::ProgressBar(progress, ImVec2(150.0f, 0.0f), downloaded ? "ready" : nullptr);
	ImGui::SameLine();

	ImGui::BeginDisabled(!connected);
	if (ImGui::Button("Load"))
	{
		m_client.RequestScene(sceneId);
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	if (ImGui::Button("Cancel"))
	{
		m_client.CancelAndUnloadScene(sceneId);
	}

	ImGui::PopID();
}

void rsv::SceneStreamPanel::PumpFinishedScenes()
{
	for (ui32 sceneId = 0; sceneId < m_sceneCount; sceneId++)
	{
		if (!m_client.IsSceneDownloaded(sceneId))
		{
			continue;
		}

		//Without a callback the scene stays inside the client so the row keeps reporting "ready".
		if (!m_onSceneReady)
		{
			return;
		}

		std::optional<DownloadedScene> scene = m_client.ConsumeDownloadedScene(sceneId);
		if (scene)
		{
			m_onSceneReady(std::move(*scene));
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
