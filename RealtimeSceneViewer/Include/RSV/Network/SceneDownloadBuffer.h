#pragma once
#include <RSV/Core/Core.h>
#include <RSV/Network/NetworkProtocol.h>
#include <RSV/Network/NetworkTypes.h>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

namespace rsv
{
	//Thread safe reassembly state for one scene download.
	//The receive thread writes chunks while the UI thread polls progress, so every access to the
	//payload buffers is guarded by m_mutex and the progress/cancel flags are atomics.
	class SceneDownloadBuffer
	{
		public:
			enum class ChunkResult
			{
				Accepted,
				Ignored,
				Invalid
			};

			explicit SceneDownloadBuffer(ui32 sceneId);

			SceneDownloadBuffer(const SceneDownloadBuffer&) = delete;
			SceneDownloadBuffer& operator=(const SceneDownloadBuffer&) = delete;

			ui32 GetSceneId() const noexcept
			{
				return m_sceneId;
			}

			//Allocates the per object byte buffers described by the manifest.
			//Returns false when a size is out of range and the manifest must be rejected.
			bool Begin(const net::SceneManifestHeader& manifest, const std::vector<net::SceneObjectDesc>& objects);

			bool IsInitialized() const noexcept
			{
				return m_initialized.load();
			}

			//Copies one chunk into its object buffer. Out of range writes are rejected.
			ChunkResult WriteChunk(ui32 objectIndex, std::uint64_t offset, const void* data, ui32 size);

			f32 GetProgress() const noexcept
			{
				return m_progress.load();
			}

			bool IsComplete() const noexcept;

			void MarkCancelled() noexcept
			{
				m_cancelled.store(true);
			}

			bool IsCancelled() const noexcept
			{
				return m_cancelled.load();
			}

			//Drops received bytes but keeps the buffer usable for a re-request.
			void Reset();

			std::vector<net::SceneObjectDesc> GetObjects() const;
			std::uint64_t GetReceivedBytes() const;
			std::uint64_t GetTotalBytes() const;

			//Moves the reassembled bytes out of the buffer and into a client side scene.
			DownloadedScene TakeScene();

		private:
			void UpdateProgressLocked() noexcept;

			ui32 m_sceneId{};
			mutable std::mutex m_mutex{};
			std::vector<net::SceneObjectDesc> m_objects{};
			std::vector<std::vector<char>> m_objectData{};
			std::uint64_t m_totalBytes{};
			std::uint64_t m_receivedBytes{};
			std::atomic<bool> m_initialized{ false };
			std::atomic<bool> m_cancelled{ false };
			std::atomic<f32> m_progress{ 0.0f };
	};
}
