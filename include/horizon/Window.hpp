/**
 * @file Window.hpp
 * @brief Non-copyable RAII wrapper around a GLFW OpenGL 3.3 Core window.
 */
#pragma once

#include <string>

// Forward declaration: GLFW is used internally.
struct GLFWwindow;

namespace horizon
{
    /// @brief Manages a GLFW window, OpenGL context presentation, VSync, and OS event polling.
    class Window
    {
    public:
        Window();
        ~Window();

        // A Window cannot be copied.
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        /// @brief Creates the OS window and initializes its OpenGL 3.3 Core context.
        /// @return true on success.
        bool create(int width, int height, const std::string& title);

        /// @brief Processes pending OS and GLFW input events.
        void pollEvents() const;
        /// @brief Presents the rendered backbuffer to the window.
        void swapBuffers() const;

        /// @brief Returns true if the user or OS requested window close.
        bool shouldClose() const;
        /// @brief Requests that the window close on the next frame check.
        void requestClose() const;
        /// @brief Returns the underlying GLFWwindow pointer.
        GLFWwindow* nativeHandle() const;

        /// @brief Returns current framebuffer width in pixels.
        int width() const;
        /// @brief Returns current framebuffer height in pixels.
        int height() const;

        /// @brief Enables or disables vertical synchronization (swap interval).
        void setVSync(bool enabled);
        /// @brief Returns whether VSync is currently enabled.
        bool isVSyncEnabled() const noexcept;
        /// @brief Updates the window title bar text.
        void setTitle(const std::string& title) const;

    private:
        GLFWwindow* handle;
        bool glfwInitialized;
        bool vsyncEnabled = true;
    };
}
