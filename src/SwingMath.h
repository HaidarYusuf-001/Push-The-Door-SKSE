#pragma once
// Matematika murni (tanpa dependensi game) supaya bisa dites terpisah.
#include <cmath>

namespace swing
{
	struct Vec3
	{
		float x{}, y{}, z{};
		Vec3 operator+(const Vec3& o) const { return { x + o.x, y + o.y, z + o.z }; }
		Vec3 operator-(const Vec3& o) const { return { x - o.x, y - o.y, z - o.z }; }
		Vec3 operator*(float s) const { return { x * s, y * s, z * s }; }
		float Dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
		Vec3 Cross(const Vec3& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
		float Length() const { return std::sqrt(Dot(*this)); }
	};

	struct Mat3
	{
		float m[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };

		Mat3 Transpose() const
		{
			Mat3 r;
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 3; ++j) r.m[i][j] = m[j][i];
			return r;
		}
		Mat3 operator*(const Mat3& o) const
		{
			Mat3 r;
			for (int i = 0; i < 3; ++i)
				for (int j = 0; j < 3; ++j)
					r.m[i][j] = m[i][0] * o.m[0][j] + m[i][1] * o.m[1][j] + m[i][2] * o.m[2][j];
			return r;
		}
		Vec3 operator*(const Vec3& v) const
		{
			return { m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
				m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
				m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z };
		}
	};

	// Transform lokal sebuah node (relatif terhadap parent).
	struct Pose
	{
		Mat3 rot;
		Vec3 pos;
		float scale{ 1.0f };
	};

	constexpr float kRestAngle = 0.0087f;    // 0.5 derajat
	constexpr float kDecideAngle = 0.0175f;  // 1 derajat
	constexpr float kMinLever = 16.0f;       // pusat daun pintu harus cukup jauh dari engsel

	inline float RotationAngle(const Mat3& d)
	{
		float c = (d.m[0][0] + d.m[1][1] + d.m[2][2] - 1.0f) * 0.5f;
		c = c > 1.0f ? 1.0f : (c < -1.0f ? -1.0f : c);
		return std::acos(c);
	}

	// Rotasi yang diterapkan animasi terhadap posisi tertutup.
	inline Mat3 Delta(const Pose& rest, const Pose& now) { return now.rot * rest.rot.Transpose(); }

	// true jika sumbu rotasinya (kira-kira) vertikal: pintu ayun, bukan trapdoor.
	inline bool IsVerticalSwing(const Mat3& delta, const Vec3& up)
	{
		const Vec3 axis{ delta.m[2][1] - delta.m[1][2], delta.m[0][2] - delta.m[2][0], delta.m[1][0] - delta.m[0][1] };
		const float length = axis.Length();
		return length > 1e-4f && std::fabs(axis.Dot(up)) / length > 0.95f;
	}

	// Normal bidang pintu saat tertutup (horizontal). false jika tidak bisa ditentukan.
	// leaf = pusat geometri daun pintu dalam ruang lokal node.
	inline bool DoorNormal(const Pose& rest, const Vec3& leaf, const Vec3& up, Vec3& normal)
	{
		Vec3 arm = rest.rot * (leaf * rest.scale);
		arm = arm - up * arm.Dot(up);
		if (arm.Length() < kMinLever) return false;
		normal = up.Cross(arm);
		normal = normal * (1.0f / normal.Length());
		return true;
	}

	// true jika animasi vanilla menggerakkan daun pintu KE ARAH aktor.
	inline bool SwingsTowardActor(const Pose& rest, const Pose& now, const Vec3& leaf, const Vec3& normal, const Vec3& actor)
	{
		const Vec3 closed = rest.pos + rest.rot * (leaf * rest.scale);
		const Vec3 moved = now.pos + now.rot * (leaf * now.scale);
		const float side = (actor - closed).Dot(normal);
		const float move = (moved - closed).Dot(normal);
		return side * move > 0.0f;
	}

	// Cerminkan gerakan terhadap bidang pintu.
	inline Pose Mirror(const Pose& rest, const Pose& now, const Vec3* normal)
	{
		Pose out = now;
		out.rot = Delta(rest, now).Transpose() * rest.rot;
		if (normal) {
			const Vec3 d = now.pos - rest.pos;
			out.pos = rest.pos + d - *normal * (2.0f * d.Dot(*normal));
		}
		return out;
	}
}
