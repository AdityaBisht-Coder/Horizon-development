using System;

namespace Horizon.Core
{
    /// <summary>
    /// Represents a three-component floating-point vector in Horizon Engine's right-handed coordinate system
    /// (<c>+X</c> right, <c>+Y</c> up, <c>-Z</c> forward).
    /// </summary>
    /// <example>
    /// <code>
    /// Vec3 move = (Vec3.Forward * 5.0f) + (Vec3.Right * 2.0f);
    /// Vec3 dir = move.Normalized;
    /// </code>
    /// </example>
    public struct Vec3
    {
        /// <summary>X component of the vector.</summary>
        public float X;

        /// <summary>Y component of the vector.</summary>
        public float Y;

        /// <summary>Z component of the vector.</summary>
        public float Z;

        /// <summary>
        /// Initializes a new <see cref="Vec3"/> with the specified components.
        /// </summary>
        /// <param name="x">The X component.</param>
        /// <param name="y">The Y component.</param>
        /// <param name="z">The Z component.</param>
        public Vec3(float x, float y, float z)
        {
            X = x;
            Y = y;
            Z = z;
        }

        /// <summary>Gets the zero vector <c>(0, 0, 0)</c>.</summary>
        public static Vec3 Zero => new Vec3(0f, 0f, 0f);

        /// <summary>Gets the unit vector <c>(1, 1, 1)</c>.</summary>
        public static Vec3 One => new Vec3(1f, 1f, 1f);

        /// <summary>Gets the world-up direction vector <c>(0, 1, 0)</c>.</summary>
        public static Vec3 Up => new Vec3(0f, 1f, 0f);

        /// <summary>Gets the forward direction vector <c>(0, 0, -1)</c>.</summary>
        public static Vec3 Forward => new Vec3(0f, 0f, -1f);

        /// <summary>Gets the right direction vector <c>(1, 0, 0)</c>.</summary>
        public static Vec3 Right => new Vec3(1f, 0f, 0f);

        /// <summary>Gets the squared Euclidean length of this vector.</summary>
        public float LengthSquared => X * X + Y * Y + Z * Z;

        /// <summary>Gets the Euclidean length of this vector.</summary>
        public float Length => MathF.Sqrt(LengthSquared);

        /// <summary>
        /// Gets a unit-length copy of this vector, or <see cref="Zero"/> if its length is at or below <c>1e-6</c>.
        /// </summary>
        public Vec3 Normalized
        {
            get
            {
                float len = Length;
                return len > 1e-6f ? new Vec3(X / len, Y / len, Z / len) : Zero;
            }
        }

        /// <summary>Computes the dot product of two vectors.</summary>
        /// <param name="a">First vector.</param>
        /// <param name="b">Second vector.</param>
        /// <returns>The scalar dot product <c>a · b</c>.</returns>
        public static float Dot(Vec3 a, Vec3 b) => a.X * b.X + a.Y * b.Y + a.Z * b.Z;

        /// <summary>Computes the cross product of two vectors.</summary>
        /// <param name="a">First vector.</param>
        /// <param name="b">Second vector.</param>
        /// <returns>A vector perpendicular to both <paramref name="a"/> and <paramref name="b"/>.</returns>
        public static Vec3 Cross(Vec3 a, Vec3 b) => new Vec3(
            a.Y * b.Z - a.Z * b.Y,
            a.Z * b.X - a.X * b.Z,
            a.X * b.Y - a.Y * b.X
        );

        /// <summary>Linearly interpolates between two vectors without clamping <paramref name="t"/>.</summary>
        /// <param name="a">Start vector.</param>
        /// <param name="b">End vector.</param>
        /// <param name="t">Interpolation factor.</param>
        /// <returns>The interpolated vector.</returns>
        public static Vec3 Lerp(Vec3 a, Vec3 b, float t) => new Vec3(
            a.X + (b.X - a.X) * t,
            a.Y + (b.Y - a.Y) * t,
            a.Z + (b.Z - a.Z) * t
        );

        /// <summary>Adds two vectors component-wise.</summary>
        /// <param name="a">Left operand.</param>
        /// <param name="b">Right operand.</param>
        /// <returns>The component-wise sum.</returns>
        public static Vec3 operator +(Vec3 a, Vec3 b) => new Vec3(a.X + b.X, a.Y + b.Y, a.Z + b.Z);

        /// <summary>Subtracts <paramref name="b"/> from <paramref name="a"/> component-wise.</summary>
        /// <param name="a">Left operand.</param>
        /// <param name="b">Right operand.</param>
        /// <returns>The component-wise difference.</returns>
        public static Vec3 operator -(Vec3 a, Vec3 b) => new Vec3(a.X - b.X, a.Y - b.Y, a.Z - b.Z);

        /// <summary>Negates all components of a vector.</summary>
        /// <param name="v">Vector to negate.</param>
        /// <returns>The negated vector.</returns>
        public static Vec3 operator -(Vec3 v) => new Vec3(-v.X, -v.Y, -v.Z);

        /// <summary>Scales a vector by a scalar value.</summary>
        /// <param name="v">Vector operand.</param>
        /// <param name="s">Scalar multiplier.</param>
        /// <returns>The scaled vector.</returns>
        public static Vec3 operator *(Vec3 v, float s) => new Vec3(v.X * s, v.Y * s, v.Z * s);

        /// <summary>Scales a vector by a scalar value.</summary>
        /// <param name="s">Scalar multiplier.</param>
        /// <param name="v">Vector operand.</param>
        /// <returns>The scaled vector.</returns>
        public static Vec3 operator *(float s, Vec3 v) => v * s;

        /// <summary>Divides a vector by a scalar value.</summary>
        /// <param name="v">Vector operand.</param>
        /// <param name="s">Scalar divisor.</param>
        /// <returns>The divided vector.</returns>
        public static Vec3 operator /(Vec3 v, float s) => new Vec3(v.X / s, v.Y / s, v.Z / s);

        /// <summary>Formats the vector as <c>(X, Y, Z)</c> with two decimal places.</summary>
        /// <returns>Formatted string representation.</returns>
        public override string ToString() => $"({X:F2}, {Y:F2}, {Z:F2})";
    }

    /// <summary>
    /// Marks a field on a <see cref="GameBehaviour"/> subclass to be exposed in the Horizon Studio Inspector
    /// and serialized inside <c>HORIZON_SCENE 2</c> (<c>SCRIPT_FIELD</c>) records across hot-reloads.
    /// Supported field types: <c>float</c>, <c>int</c>, <c>bool</c>, <c>string</c>, and <see cref="Vec3"/>.
    /// </summary>
    [AttributeUsage(AttributeTargets.Field)]
    public sealed class SerializeFieldAttribute : Attribute
    {
    }

    /// <summary>
    /// Keyboard key codes matching GLFW key constants for use with <see cref="Input"/>.
    /// </summary>
    public enum KeyCode
    {
        /// <summary>Space bar key.</summary>
        Space = 32,
        /// <summary>A key.</summary>
        A = 65,
        /// <summary>B key.</summary>
        B = 66,
        /// <summary>C key.</summary>
        C = 67,
        /// <summary>D key.</summary>
        D = 68,
        /// <summary>E key.</summary>
        E = 69,
        /// <summary>F key.</summary>
        F = 70,
        /// <summary>G key.</summary>
        G = 71,
        /// <summary>H key.</summary>
        H = 72,
        /// <summary>I key.</summary>
        I = 73,
        /// <summary>J key.</summary>
        J = 74,
        /// <summary>K key.</summary>
        K = 75,
        /// <summary>L key.</summary>
        L = 76,
        /// <summary>M key.</summary>
        M = 77,
        /// <summary>N key.</summary>
        N = 78,
        /// <summary>O key.</summary>
        O = 79,
        /// <summary>P key.</summary>
        P = 80,
        /// <summary>Q key.</summary>
        Q = 81,
        /// <summary>R key.</summary>
        R = 82,
        /// <summary>S key.</summary>
        S = 83,
        /// <summary>T key.</summary>
        T = 84,
        /// <summary>U key.</summary>
        U = 85,
        /// <summary>V key.</summary>
        V = 86,
        /// <summary>W key.</summary>
        W = 87,
        /// <summary>X key.</summary>
        X = 88,
        /// <summary>Y key.</summary>
        Y = 89,
        /// <summary>Z key.</summary>
        Z = 90,
        /// <summary>Escape key.</summary>
        Escape = 256,
        /// <summary>Enter / Return key.</summary>
        Enter = 257,
        /// <summary>Tab key.</summary>
        Tab = 258,
        /// <summary>Right arrow key.</summary>
        Right = 262,
        /// <summary>Left arrow key.</summary>
        Left = 263,
        /// <summary>Down arrow key.</summary>
        Down = 264,
        /// <summary>Up arrow key.</summary>
        Up = 265,
        /// <summary>F5 function key (toggles Play Mode in Horizon Studio).</summary>
        F5 = 294,
        /// <summary>Left Shift modifier key.</summary>
        LeftShift = 340,
        /// <summary>Left Control modifier key.</summary>
        LeftControl = 341
    }
}
