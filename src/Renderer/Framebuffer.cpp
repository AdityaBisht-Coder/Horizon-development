#include "horizon/Renderer/Framebuffer.hpp"

#include "horizon/Core/Logger.hpp"

#include <glad/gl.h>

#include <string>

namespace horizon
{
    namespace
    {
        constexpr int kMaxFramebufferDim = 8192;

        bool isValidDimension(int w, int h)
        {
            return w > 0 && h > 0 && w <= kMaxFramebufferDim && h <= kMaxFramebufferDim;
        }
    }

    Framebuffer::~Framebuffer()
    {
        destroy();
    }

    bool Framebuffer::createColorDepth(int w, int h)
    {
        if (!isValidDimension(w, h))
        {
            Logger::instance().error(
                "Framebuffer: Invalid color-depth dimensions " +
                std::to_string(w) + "x" + std::to_string(h)
            );
            return false;
        }
        destroy();

        width = w;
        height = h;
        depthOnly = false;

        glGenFramebuffers(1, &fbo);
        if (fbo == 0)
        {
            Logger::instance().error("Framebuffer: glGenFramebuffers failed.");
            return false;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &colorTexture);
        glBindTexture(GL_TEXTURE_2D, colorTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);

        glGenRenderbuffers(1, &depthRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRbo);

        const unsigned int status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            Logger::instance().error(
                "Framebuffer: Incomplete color-depth framebuffer (status=" +
                std::to_string(status) + ")."
            );
            destroy();
            return false;
        }
        return true;
    }

    bool Framebuffer::createDepthOnly(int w, int h)
    {
        if (!isValidDimension(w, h))
        {
            Logger::instance().error(
                "Framebuffer: Invalid depth-only dimensions " +
                std::to_string(w) + "x" + std::to_string(h)
            );
            return false;
        }
        destroy();

        width = w;
        height = h;
        depthOnly = true;

        glGenFramebuffers(1, &fbo);
        if (fbo == 0)
        {
            Logger::instance().error("Framebuffer: glGenFramebuffers failed for shadow map.");
            return false;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);

        glGenTextures(1, &depthTexture);
        glBindTexture(GL_TEXTURE_2D, depthTexture);
        glTexImage2D(
            GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
            width, height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr
        );
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        const float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);

        const unsigned int status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            Logger::instance().error(
                "Framebuffer: Incomplete depth framebuffer (status=" +
                std::to_string(status) + ")."
            );
            destroy();
            return false;
        }
        return true;
    }

    bool Framebuffer::resize(int w, int h)
    {
        if (!isValidDimension(w, h)) return false;
        if (fbo != 0 && width == w && height == h) return true;
        return depthOnly ? createDepthOnly(w, h) : createColorDepth(w, h);
    }

    void Framebuffer::destroy()
    {
        if (colorTexture != 0) { glDeleteTextures(1, &colorTexture); colorTexture = 0; }
        if (depthTexture != 0) { glDeleteTextures(1, &depthTexture); depthTexture = 0; }
        if (depthRbo != 0) { glDeleteRenderbuffers(1, &depthRbo); depthRbo = 0; }
        if (fbo != 0) { glDeleteFramebuffers(1, &fbo); fbo = 0; }
        width = 0;
        height = 0;
    }

    void Framebuffer::bind() const
    {
        if (fbo == 0) return;
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, width, height);
    }

    void Framebuffer::unbind() const
    {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    bool Framebuffer::isValid() const noexcept { return fbo != 0; }
    unsigned int Framebuffer::getFboId() const noexcept { return fbo; }
    unsigned int Framebuffer::getColorTexture() const noexcept { return colorTexture; }
    unsigned int Framebuffer::getDepthTexture() const noexcept { return depthTexture; }
    int Framebuffer::getWidth() const noexcept { return width; }
    int Framebuffer::getHeight() const noexcept { return height; }
}
