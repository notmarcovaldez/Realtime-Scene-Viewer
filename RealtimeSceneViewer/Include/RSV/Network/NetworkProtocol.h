#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

//Binary wire contract shared by RSV::NetworkClient and SceneServer.
//Every TCP message is a PacketHeader followed by payloadSize bytes of payload.
//The structs are packed so both processes agree on the layout byte for byte.
namespace rsv::net
{
	inline constexpr std::uint32_t PacketMagic{ 0x52535631 };	//'RSV1'
	inline constexpr std::size_t ModelNameCapacity{ 64 };
	inline constexpr std::uint32_t ModelChunkDataSize{ 8192 };
	inline constexpr std::uint32_t MaxSceneObjects{ 64 };
	inline constexpr std::uint32_t MaxPacketPayloadSize{ 4 * 1024 * 1024 };
	inline constexpr std::uint64_t MaxModelByteSize{ 128ull * 1024ull * 1024ull };
	inline constexpr std::uint64_t MaxSceneByteSize{ 256ull * 1024ull * 1024ull };

	enum class MessageType : std::uint32_t
	{
		REQ_LOAD_SCENE = 1,
		RES_SCENE_MANIFEST = 2,
		RES_MODEL_CHUNK = 3,
		RES_SCENE_COMPLETE = 4,
		REQ_CANCEL_SCENE = 5,
		PING = 6,
		PONG = 7
	};

#pragma pack(push, 1)
	struct PacketHeader
	{
		std::uint32_t magic{ PacketMagic };
		MessageType type{ MessageType::PING };
		std::uint32_t sceneId{};
		std::uint32_t payloadSize{};
	};

	struct SceneObjectDesc
	{
		char modelName[ModelNameCapacity]{};
		float position[3]{};
		float rotation[3]{};	//Degrees, converted by the client
		float scale[3]{};
		std::uint64_t objByteSize{};
	};

	struct SceneManifestHeader
	{
		std::uint32_t objectCount{};
		std::uint32_t reserved{};
		std::uint64_t totalBytes{};
	};

	struct ModelChunkHeader
	{
		std::uint32_t objectIndex{};
		std::uint32_t chunkOffset{};
		std::uint32_t chunkSize{};
	};
#pragma pack(pop)

	static_assert(sizeof(PacketHeader) == 16, "PacketHeader must stay 16 bytes on the wire");
	static_assert(sizeof(SceneObjectDesc) == 108, "SceneObjectDesc must stay 108 bytes on the wire");
	static_assert(sizeof(SceneManifestHeader) == 16, "SceneManifestHeader must stay 16 bytes on the wire");
	static_assert(sizeof(ModelChunkHeader) == 12, "ModelChunkHeader must stay 12 bytes on the wire");
	static_assert(ModelChunkDataSize + sizeof(ModelChunkHeader) <= MaxPacketPayloadSize, "Chunk packets must fit in one payload");

	inline bool IsValidHeader(const PacketHeader& header) noexcept
	{
		return header.magic == PacketMagic;
	}

	inline bool IsValidMessageType(MessageType type) noexcept
	{
		return type >= MessageType::REQ_LOAD_SCENE && type <= MessageType::PONG;
	}

	inline const char* MessageTypeName(MessageType type) noexcept
	{
		switch (type)
		{
			case MessageType::REQ_LOAD_SCENE: return "REQ_LOAD_SCENE";
			case MessageType::RES_SCENE_MANIFEST: return "RES_SCENE_MANIFEST";
			case MessageType::RES_MODEL_CHUNK: return "RES_MODEL_CHUNK";
			case MessageType::RES_SCENE_COMPLETE: return "RES_SCENE_COMPLETE";
			case MessageType::REQ_CANCEL_SCENE: return "REQ_CANCEL_SCENE";
			case MessageType::PING: return "PING";
			case MessageType::PONG: return "PONG";
			default: return "UNKNOWN";
		}
	}

	inline void SetModelName(char (&destination)[ModelNameCapacity], const std::string& name) noexcept
	{
		const std::size_t maximumLength = ModelNameCapacity - 1;
		const std::size_t length = name.size() < maximumLength ? name.size() : maximumLength;

		std::memcpy(destination, name.data(), length);
		destination[length] = '\0';
	}

	inline std::string GetModelName(const char (&source)[ModelNameCapacity])
	{
		std::size_t length = 0;
		while (length < ModelNameCapacity && source[length] != '\0')
		{
			length++;
		}

		return std::string{ source, length };
	}
}
