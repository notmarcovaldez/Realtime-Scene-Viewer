#pragma once
#include <RSV/Core/Core.h>
#include <memory>

namespace rsv
{
	class Texture
	{
		rsv_disable_copy(Texture)

	public:
		//CONSTRUCTOR
		Texture() = default;
		Texture(i32 width, i32 height, const ui8* rgbaPixels);

		//Allow moving the texture
		Texture(Texture&& movedTexture) noexcept;
		Texture& operator=(Texture&& movedTexture) noexcept;

		//FUNCTIONS
		void BindTexture(ui32 slot = 0) const noexcept;
		void UnbindTexture() const noexcept;
		static std::shared_ptr<Texture> CreateRenderTarget(i32 width, i32 height);

		//GETTERS & SETTERS
		ui32 GetID() const noexcept;
		i32 GetTextureWidth() const noexcept;
		i32 GetTextureHeight() const noexcept;
		bool IsValid() const noexcept;

		//DESTRUCTORS
		~Texture();

	private:
		void ReleaseTexture() noexcept;

	private:
		ui32 m_ID{ 0 };
		i32 m_width{ 0 };
		i32 m_height{ 0 };
	};
}