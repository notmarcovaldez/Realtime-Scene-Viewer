#include <RSV/Resource/Texture.h>
#include <glad/glad.h>
#include <memory>

namespace rsv
{
	Texture::Texture(i32 width, i32 height, const ui8* rgbaPixels) : 
		m_width(width), 
		m_height(height)
	{
		//If the texture does not exist, dont create
		if (rgbaPixels == nullptr || m_width <= 0 || m_height <= 0)
		{
			return;
		}

		//Creating textures using glad
		//Bind to slot
		glGenTextures(1, &m_ID);
		glBindTexture(GL_TEXTURE_2D, m_ID);
		
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_width, m_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels);
		//Unbind slot
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	Texture::Texture(Texture&& movedTexture) noexcept :
		m_ID(movedTexture.m_ID),
		m_width(movedTexture.m_width),
		m_height(movedTexture.m_height)
	{
		movedTexture.m_ID = 0;
		movedTexture.m_width = 0;
		movedTexture.m_height = 0;
	}

	Texture& Texture::operator=(Texture&& movedTexture) noexcept
	{
		if (this != &movedTexture)
		{
			ReleaseTexture();

			m_ID = movedTexture.m_ID;
			m_width = movedTexture.m_width;
			m_height = movedTexture.m_height;

			movedTexture.m_ID = 0;
			movedTexture.m_width = 0;
			movedTexture.m_height = 0;
		}
		return *this;
	}

	void Texture::BindTexture(ui32 slot) const noexcept
	{
		glActiveTexture(GL_TEXTURE0 + slot);
		glBindTexture(GL_TEXTURE_2D, m_ID);
	}

	void Texture::UnbindTexture() const noexcept
	{
		glBindTexture(GL_TEXTURE_2D, 0);
	}

	//This creates a render target for the image to be placed onto the scene panel
	std::shared_ptr<Texture> Texture::CreateRenderTarget(i32 width, i32 height)
	{
		auto texture = std::make_shared<Texture>();
		texture->m_width = width;
		texture->m_height = height;

		glGenTextures(1, &texture->m_ID);
		glBindTexture(GL_TEXTURE_2D, texture->m_ID);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
		glBindTexture(GL_TEXTURE_2D, 0);

		return texture;
	}

	ui32 Texture::GetID() const noexcept 
	{ 
		return m_ID;
	}

	i32 Texture::GetTextureWidth() const noexcept 
	{ 
		return m_width; 
	}

	i32 Texture::GetTextureHeight() const noexcept 
	{ 
		return m_height;
	}

	bool Texture::IsValid() const noexcept 
	{ 
		return m_ID != 0;
	}

	void Texture::ReleaseTexture() noexcept
	{
		if (m_ID != 0)
		{
			glDeleteTextures(1, &m_ID);
			m_ID = 0;
		}
	}

	Texture::~Texture()
	{
		ReleaseTexture();
	}
}