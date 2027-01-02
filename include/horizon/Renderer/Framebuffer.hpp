/**
 * @file Framebuffer.hpp
 * @brief OpenGL 3.3 off-screen framebuffer object wrapper with dimension and completeness guards.
 */
#pragma once

namespace horizon
{
    /// @brief Public class Framebuffer declared in Framebuffer.hpp.
    class Framebuffer
    {
    public:
        Framebuffer() = default;
        ~Framebuffer();

        Framebuffer(const Framebuffer&) = delete;
        Framebuffer& operator=(const Framebuffer&) = delete;

        bool createColorDepth(int width, int height);
        bool createDepthOnly(int width, int height);
        bool resize(int width, int height);
        void destroy();

        void bind() const;
        void unbind() const;

        bool isValid() const noexcept;
        unsigned int getFboId() const noexcept;
        unsigned int getColorTexture() const noexcept;
        unsigned int getDepthTexture() const noexcept;
        int getWidth() const noexcept;
        int getHeight() const noexcept;

    private:
        unsigned int fbo = 0;
        unsigned int colorTexture = 0;
        unsigned int depthTexture = 0;
        unsigned int depthRbo = 0;
        int width = 0;
        int height = 0;
        bool depthOnly = false;
    };
}
