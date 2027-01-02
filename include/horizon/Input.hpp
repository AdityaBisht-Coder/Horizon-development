
/**
 * @file Input.hpp
 * @brief GLFW-backed keyboard, mouse button, cursor delta, and scroll-wheel polling wrapper.
 */
#pragma once

struct GLFWwindow;

namespace horizon
{
    /// @brief Polls keyboard, mouse, scroll delta, and cursor-capture state for a GLFW window.
    class Input
    {
    public:
        Input();
        ~Input();

        bool initialize(GLFWwindow* window);

        void update();

        bool isKeyPressed(int key) const;
        bool isMouseButtonPressed(int button) const;

        float mouseDeltaX() const;
        float mouseDeltaY() const;

        // Returns accumulated scroll movement and resets it.
        float consumeScrollDeltaY();

        void setCursorCaptured(bool captured);
        bool isCursorCaptured() const;

    private:
        static void scrollCallback(
            GLFWwindow* window,
            double xOffset,
            double yOffset
        );

        GLFWwindow* window;

        double previousMouseX;
        double previousMouseY;

        float deltaX;
        float deltaY;
        float scrollDeltaY;

        bool firstMouse;
        bool cursorCaptured;
        bool initialized;
    };
}
