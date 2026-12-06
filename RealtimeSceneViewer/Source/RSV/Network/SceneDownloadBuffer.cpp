#include <RSV/Network/SceneDownloadBuffer.h>
#include <algorithm>
#include <cstring>

rsv::SceneDownloadBuffer::SceneDownloadBuffer(ui32 sceneId) :
	m_sceneId(sceneId)
{
}

bool rsv::SceneDownloadBuffer::Begin(const net::SceneManifestHeader& manifest, const std::vector<net::SceneObjectDesc>& objects)
{
	const std::lock_guard<std::mutex> lock{ m_mutex };

	std::uint64_t totalBytes = 0;
	for (const net::SceneObjectDesc& object : objects)
	{
		if (object.objByteSize > net::MaxModelByteSize)
		{
			return false;
		}

		totalBytes += object.objByteSize;
	}

	if (totalBytes > net::MaxSceneByteSize)
	{
		return false;
	}

	m_objects = objects;
	m_objectData.assign(objects.size(), std::vector<char>{});
	m_receivedBytes = 0;

	for (std::size_t index = 0; index < objects.size(); index++)
	{
		//Trust the per object sizes over the manifest total, the manifest total is only a hint.
		m_objectData[index].assign(static_cast<std::size_t>(objects[index].objByteSize), '\0');
	}

	m_totalBytes = totalBytes > 0 ? totalBytes : manifest.totalBytes;
	m_initialized.store(true);
	m_cancelled.store(false);
	UpdateProgressLocked();
	return true;
}

rsv::SceneDownloadBuffer::ChunkResult rsv::SceneDownloadBuffer::WriteChunk(ui32 objectIndex, std::uint64_t offset, const void* data, ui32 size)
{
	if (!m_initialized.load() || data == nullptr || size == 0)
	{
		return size == 0 ? ChunkResult::Ignored : ChunkResult::Invalid;
	}

	const std::lock_guard<std::mutex> lock{ m_mutex };

	if (objectIndex >= m_objectData.size() || m_cancelled.load())
	{
		return ChunkResult::Ignored;
	}

	std::vector<char>& target = m_objectData[objectIndex];
	if (offset > target.size() || offset + size > target.size())
	{
		return ChunkResult::Invalid;
	}

	std::memcpy(target.data() + offset, data, size);
	m_receivedBytes += size;
	if (m_receivedBytes > m_totalBytes)
	{
		m_receivedBytes = m_totalBytes;
	}

	UpdateProgressLocked();
	return ChunkResult::Accepted;
}

bool rsv::SceneDownloadBuffer::IsComplete() const noexcept
{
	if (!m_initialized.load())
	{
		return false;
	}

	const std::lock_guard<std::mutex> lock{ m_mutex };
	return m_initialized.load() && m_receivedBytes >= m_totalBytes;
}

void rsv::SceneDownloadBuffer::Reset()
{
	const std::lock_guard<std::mutex> lock{ m_mutex };

	for (std::vector<char>& data : m_objectData)
	{
		std::fill(data.begin(), data.end(), '\0');
	}

	m_receivedBytes = 0;
	m_cancelled.store(false);
	UpdateProgressLocked();
}

std::vector<rsv::net::SceneObjectDesc> rsv::SceneDownloadBuffer::GetObjects() const
{
	const std::lock_guard<std::mutex> lock{ m_mutex };
	return m_objects;
}

std::uint64_t rsv::SceneDownloadBuffer::GetReceivedBytes() const
{
	const std::lock_guard<std::mutex> lock{ m_mutex };
	return m_receivedBytes;
}

std::uint64_t rsv::SceneDownloadBuffer::GetTotalBytes() const
{
	const std::lock_guard<std::mutex> lock{ m_mutex };
	return m_totalBytes;
}

rsv::DownloadedScene rsv::SceneDownloadBuffer::TakeScene()
{
	const std::lock_guard<std::mutex> lock{ m_mutex };

	DownloadedScene scene{};
	scene.sceneId = m_sceneId;
	scene.totalBytes = m_totalBytes;
	scene.models.reserve(m_objects.size());

	for (std::size_t index = 0; index < m_objects.size(); index++)
	{
		const net::SceneObjectDesc& descriptor = m_objects[index];

		DownloadedModelInstance model{};
		model.modelName = net::GetModelName(descriptor.modelName);
		model.objData = std::move(m_objectData[index]);
		model.position = Vec3{ descriptor.position[0], descriptor.position[1], descriptor.position[2] };
		model.rotationDegrees = Vec3{ descriptor.rotation[0], descriptor.rotation[1], descriptor.rotation[2] };
		model.scale = Vec3{ descriptor.scale[0], descriptor.scale[1], descriptor.scale[2] };

		scene.models.push_back(std::move(model));
	}

	return scene;
}

void rsv::SceneDownloadBuffer::UpdateProgressLocked() noexcept
{
	if (m_totalBytes == 0)
	{
		m_progress.store(0.0f);
		return;
	}

	f32 progress = static_cast<f32>(m_receivedBytes) / static_cast<f32>(m_totalBytes);
	progress = std::clamp(progress, 0.0f, 1.0f);
	m_progress.store(progress);
}
