#include "DoorSwing.h"

#include "Clearance.h"
#include "ClearanceMath.h"
#include "DoorExclusion.h"
#include "Passable.h"
#include "Settings.h"
#include "SwingMath.h"

extern Settings g_settings;

namespace
{
	using RE::FormID;
	using OpenState = RE::BGSOpenCloseForm::OPEN_STATE;

	enum class Decision
	{
		kUndecided,
		kVanilla,
		kMirrored
	};

	struct Node
	{
		RE::NiPointer<RE::NiAVObject> object;  // keeps the node alive so its address is not reused
		swing::Pose rest;                      // closed pose
		swing::Pose written;                   // last pose we wrote
		swing::Pose source;                    // original animated pose before mirroring
		bool hasWritten{ false };
		swing::Vec3 leaf;  // leaf centre in node-local space
		bool hasLeaf{ false };
	};

	struct Door
	{
		RE::ObjectRefHandle ref;
		swing::Vec3 actorPos;
		Decision decision{ Decision::kUndecided };
		Clearance::Result clearance;  // obstacles found before the door started to move
		std::vector<Node> nodes;
	};

	// Stored in the co-save: the closed pose, so it can be restored while the door is open.
	struct SavedNode
	{
		std::string name;
		swing::Pose rest;
	};

	std::shared_mutex g_lock;
	std::unordered_map<FormID, Door> g_doors;
	std::unordered_map<RE::NiAVObject*, FormID> g_index;
	std::unordered_map<FormID, std::vector<SavedNode>> g_mirrored;  // doors currently open in the mirrored direction
	std::atomic_bool g_tracking{ false };

	// ---------- type conversion ----------
	swing::Vec3 ToVec(const RE::NiPoint3& v) { return { v.x, v.y, v.z }; }

	swing::Mat3 ToMat(const RE::NiMatrix3& m)
	{
		swing::Mat3 r;
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j) r.m[i][j] = m.entry[i][j];
		return r;
	}

	swing::Pose ReadPose(const RE::NiAVObject& o) { return { ToMat(o.local.rotate), ToVec(o.local.translate), o.local.scale }; }

	void WritePose(RE::NiAVObject& o, const swing::Pose& p)
	{
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j) o.local.rotate.entry[i][j] = p.rot.m[i][j];
		o.local.translate = { p.pos.x, p.pos.y, p.pos.z };
	}

	bool SamePos(const swing::Pose& a, const swing::Pose& b) { return a.pos.x == b.pos.x && a.pos.y == b.pos.y && a.pos.z == b.pos.z; }

	bool SameRot(const swing::Pose& a, const swing::Pose& b)
	{
		for (int i = 0; i < 3; ++i)
			for (int j = 0; j < 3; ++j)
				if (a.rot.m[i][j] != b.rot.m[i][j]) return false;
		return true;
	}

	void CaptureLeaf(Node& n)
	{
		const auto& o = *n.object;
		if (n.hasLeaf || o.worldBound.radius <= 0.0f || o.world.scale <= 0.0f) return;
		const auto rel = ToVec(o.worldBound.center) - ToVec(o.world.translate);
		n.leaf = (ToMat(o.world.rotate).Transpose() * rel) * (1.0f / o.world.scale);
		n.hasLeaf = true;
	}

	// ---------- finding animated nodes ----------
	RE::NiControllerManager* FindManager(RE::NiAVObject* a_object, int a_depth = 0)
	{
		if (!a_object || a_depth > 8) return nullptr;
		for (auto c = a_object->GetControllers(); c; c = c->GetNext()) {
			if (auto manager = c->AsNiControllerManager()) return manager;
		}
		if (auto node = a_object->AsNode()) {
			for (auto& child : node->GetChildren()) {
				if (auto manager = FindManager(child.get(), a_depth + 1)) return manager;
			}
		}
		return nullptr;
	}

	// Nodes moved by the "Open" sequence. Empty for doors without one (for example
	// Havok behaviour doors), which are therefore left vanilla.
	std::vector<RE::NiAVObject*> FindAnimatedNodes(RE::NiAVObject* a_root)
	{
		std::vector<RE::NiAVObject*> out;
		auto manager = FindManager(a_root);
		if (!manager) return out;
		auto sequence = manager->GetSequenceByName("Open");
		if (!sequence) return out;
		for (std::uint32_t i = 0; i < sequence->arraySize; ++i) {
			const auto& name = sequence->idTagArray[i].avObjectName;
			if (name.empty()) continue;
			auto object = a_root->GetObjectByName(name);
			if (object && std::ranges::find(out, object) == out.end()) out.push_back(object);
		}
		return out;
	}

	// ---------- tracking (all called while g_lock is held) ----------
	void Untrack(FormID a_id)
	{
		if (auto it = g_doors.find(a_id); it != g_doors.end()) {
			for (auto& n : it->second.nodes) g_index.erase(n.object.get());
			g_doors.erase(it);
		}
		g_tracking = !g_doors.empty();
	}

	Door* Track(RE::TESObjectREFR& a_ref, RE::NiAVObject* a_root)
	{
		const auto objects = FindAnimatedNodes(a_root);
		Untrack(a_ref.GetFormID());
		if (objects.empty()) return nullptr;

		auto& door = g_doors[a_ref.GetFormID()];
		door.ref = a_ref.GetHandle();
		for (auto object : objects) {
			Node n;
			n.object.reset(object);
			n.rest = ReadPose(*object);
			g_index[object] = a_ref.GetFormID();
			door.nodes.push_back(std::move(n));
		}
		g_tracking = true;
		return &door;
	}

	// Reapply the mirrored state to newly created or newly loaded door 3D.
	void Restore(RE::TESObjectREFR& a_ref, RE::NiAVObject* a_root)
	{
		const auto id = a_ref.GetFormID();
		const auto saved = g_mirrored.find(id);
		if (saved == g_mirrored.end()) return;
		Untrack(id);

		Door door;
		door.ref = a_ref.GetHandle();
		door.decision = Decision::kMirrored;
		for (const auto& s : saved->second) {
			if (auto object = a_root->GetObjectByName(RE::BSFixedString(s.name.c_str()))) {
				Node n;
				n.object.reset(object);
				n.rest = s.rest;
				door.nodes.push_back(std::move(n));
				g_index[object] = id;
			}
		}
		if (door.nodes.empty()) return;
		g_doors[id] = std::move(door);
		g_tracking = true;
	}

	// Drop doors whose 3D is no longer loaded.
	void PurgeUnloaded()
	{
		std::vector<FormID> gone;
		for (auto& [id, door] : g_doors) {
			const auto ref = door.ref.get();
			if (!ref || !ref->Get3D()) gone.push_back(id);
		}
		for (const auto id : gone) Untrack(id);
	}

	void Arm(RE::TESObjectREFR* a_door, RE::TESObjectREFR* a_activator)
	{
		if (!g_settings.enabled || !a_door) return;

		// Only act on a closed door. While closing, the earlier decision is kept.
		const auto state = RE::BGSOpenCloseForm::GetOpenState(a_door);
		if (state == OpenState::kOpen || state == OpenState::kOpening || state == OpenState::kClosing) return;

		{
			std::unique_lock lock(g_lock);
			// Closed door: always discard the old state, whoever activates it.
			g_mirrored.erase(a_door->GetFormID());
			Untrack(a_door->GetFormID());
			PurgeUnloaded();
		}

		DoorExclusion::Log(*a_door);
		if (DoorExclusion::IsExcluded(*a_door)) return;  // cabinets etc.: leave vanilla

		if (!a_activator) return;
		auto actor = a_activator->As<RE::Actor>();
		if (!actor) return;  // levers, scripts, etc.: leave vanilla
		if (!actor->IsPlayerRef() && !g_settings.affectNPCs) return;
		if (!g_settings.affectLoadDoors && a_door->extraList.HasType<RE::ExtraTeleport>()) return;

		auto root = a_door->Get3D();
		if (!root) return;
		// Raycast before taking g_lock, so the animation hooks never wait on the physics world.
		Clearance::Result clearance;
		if (g_settings.preventBlockedPush) clearance = Clearance::Check(*a_door, *actor, FindAnimatedNodes(root));
		std::unique_lock lock(g_lock);
		if (auto door = Track(*a_door, root)) {
			door->clearance = clearance;
			door->actorPos = ToVec(actor->GetPosition());
			for (auto& n : door->nodes) CaptureLeaf(n);
		}
	}

	// Called after the animation writes the local transform, before world
	// transforms and collision are computed.
	void Adjust(RE::NiAVObject* a_object)
	{
		const auto indexed = g_index.find(a_object);
		if (indexed == g_index.end()) return;
		const auto id = indexed->second;
		auto& door = g_doors[id];

		for (auto& n : door.nodes) {
			if (n.object.get() != a_object || !a_object->parent) continue;

			auto now = ReadPose(*a_object);
			if (n.hasWritten) {
				// A channel the engine did not rewrite still holds our mirrored value:
				// restore the original so it is not mirrored twice.
				const bool sameRot = SameRot(now, n.written);
				const bool samePos = SamePos(now, n.written);
				if (sameRot && samePos) return;
				if (sameRot) now.rot = n.source.rot;
				if (samePos) now.pos = n.source.pos;
			}

			const auto delta = swing::Delta(n.rest, now);
			const float angle = swing::RotationAngle(delta);

			if (angle < swing::kRestAngle) {
				const auto ref = door.ref.get();
				if (door.decision != Decision::kUndecided && ref) {
					const auto state = RE::BGSOpenCloseForm::GetOpenState(ref.get());
					if (state == OpenState::kClosed || state == OpenState::kClosing) {
						door.decision = Decision::kUndecided;
						n.hasWritten = false;
						g_mirrored.erase(id);
					}
				}
				return;
			}

			const auto& parent = a_object->parent->world;
			const auto toParent = ToMat(parent.rotate).Transpose();
			const auto up = toParent * swing::Vec3{ 0, 0, 1 };
			// Skip trapdoors, handles, etc. Near 180 degrees the axis is undefined, so a
			// door that was already decided is still accepted.
			const bool nearFlip = angle > 2.9f && door.decision != Decision::kUndecided;
			if (!nearFlip && !swing::IsVerticalSwing(delta, up)) return;

			CaptureLeaf(n);
			swing::Vec3 normal;
			const bool hasNormal = n.hasLeaf && swing::DoorNormal(n.rest, n.leaf, up, normal);

			if (door.decision == Decision::kUndecided) {
				if (angle < swing::kDecideAngle || !hasNormal) return;
				const auto actor = (toParent * (door.actorPos - ToVec(parent.translate))) * (1.0f / parent.scale);
				const bool toward = swing::SwingsTowardActor(n.rest, now, n.leaf, normal, actor);
				const bool wantToward = clearance::WantTowardActor(door.clearance.pushBlocked, door.clearance.pullBlocked, toward);
				const bool mirror = wantToward != toward;
				door.decision = mirror ? Decision::kMirrored : Decision::kVanilla;
				if (wantToward && g_settings.noCollisionWhilePulling) {
					// Collision is changed on the main thread, outside this animation hook.
					SKSE::GetTaskInterface()->AddTask([handle = door.ref] {
						if (const auto ref = handle.get()) Passable::Start(*ref, Passable::Reason::kPull);
					});
				}
				if (mirror) {
					auto& saved = g_mirrored[id];
					saved.clear();
					for (const auto& other : door.nodes) saved.push_back({ other.object->name.c_str(), other.rest });
				}
			}

			if (door.decision == Decision::kMirrored) {
				n.source = now;
				n.written = swing::Mirror(n.rest, now, hasNormal ? &normal : nullptr);
				n.hasWritten = true;
				WritePose(*a_object, n.written);
			}
			return;
		}
	}

	// ---------- hook ----------
	struct ActivateHook
	{
		static bool thunk(RE::TESObjectDOOR* a_this, RE::TESObjectREFR* a_target, RE::TESObjectREFR* a_activator,
			std::uint8_t a_arg3, RE::TESBoundObject* a_object, std::int32_t a_count)
		{
			Arm(a_target, a_activator);
			return func(a_this, a_target, a_activator, a_arg3, a_object, a_count);
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static constexpr std::size_t idx = 0x37;
	};

	// When door 3D is rebuilt (loading a save, entering a cell), reapply the mirrored state.
	struct Clone3DHook
	{
		static RE::NiAVObject* thunk(RE::TESObjectDOOR* a_this, RE::TESObjectREFR* a_ref)
		{
			auto root = func(a_this, a_ref);
			if (g_settings.enabled && root && a_ref) {
				std::unique_lock lock(g_lock);
				const auto id = a_ref->GetFormID();
				Untrack(id);  // the old nodes are no longer valid
				// Saved by an older version or other settings: forget it.
				if (DoorExclusion::IsExcluded(*a_ref)) g_mirrored.erase(id);
				if (g_mirrored.contains(id)) {
					SKSE::log::info("Restoring door {:08X} (Clone3D)", id);
					Restore(*a_ref, root);
				}
			}
			return root;
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static constexpr std::size_t idx = 0x4A;
	};

	struct MultiTargetHook
	{
		static void thunk(RE::NiMultiTargetTransformController* a_this, RE::NiUpdateData& a_data)
		{
			func(a_this, a_data);
			if (!g_tracking.load(std::memory_order_relaxed) || !a_this->targets) return;
			const std::span targets(a_this->targets, a_this->numInterps);
			{
				std::shared_lock lock(g_lock);
				if (std::ranges::none_of(targets, [](auto* t) { return g_index.contains(t); })) return;
			}
			std::unique_lock lock(g_lock);
			for (auto target : targets) {
				if (target) Adjust(target);
			}
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static constexpr std::size_t idx = 0x27;
	};

	struct SingleTargetHook
	{
		static void thunk(RE::NiTimeController* a_this, RE::NiUpdateData& a_data)
		{
			func(a_this, a_data);
			if (!g_tracking.load(std::memory_order_relaxed) || !a_this->target) return;
			const auto target = static_cast<RE::NiAVObject*>(a_this->target);
			{
				std::shared_lock lock(g_lock);
				if (!g_index.contains(target)) return;
			}
			std::unique_lock lock(g_lock);
			Adjust(target);
		}
		static inline REL::Relocation<decltype(thunk)> func;
		static constexpr std::size_t idx = 0x27;
	};

	// Chains to the original function, so other hooks on the same slot keep working.
	template <class Hook>
	void WriteHook(REL::VariantID a_vtable)
	{
		REL::Relocation<std::uintptr_t> vtable{ a_vtable };
		Hook::func = vtable.write_vfunc(Hook::idx, Hook::thunk);
	}

	// ---------- co-save ----------
	// Holds the FormIDs of mirrored open doors and their closed poses.
	// No ESP and no scripts, so the main save is never touched.
	constexpr std::uint32_t kUniqueID = 'PTDR';
	constexpr std::uint32_t kRecord = 'MIRR';
	constexpr std::uint32_t kVersion = 1;

	void Save(SKSE::SerializationInterface* a_intfc)
	{
		std::shared_lock lock(g_lock);
		if (!a_intfc->OpenRecord(kRecord, kVersion)) return;
		a_intfc->WriteRecordData(static_cast<std::uint32_t>(g_mirrored.size()));
		for (const auto& [id, nodes] : g_mirrored) {
			a_intfc->WriteRecordData(id);
			a_intfc->WriteRecordData(static_cast<std::uint32_t>(nodes.size()));
			for (const auto& n : nodes) {
				const auto length = static_cast<std::uint32_t>(n.name.size());
				a_intfc->WriteRecordData(length);
				a_intfc->WriteRecordData(n.name.data(), length);
				a_intfc->WriteRecordData(n.rest);
			}
		}
	}

	bool ReadDoor(SKSE::SerializationInterface* a_intfc, FormID& a_id, std::vector<SavedNode>& a_nodes)
	{
		std::uint32_t count{};
		if (!a_intfc->ReadRecordData(a_id) || !a_intfc->ReadRecordData(count) || count > 64) return false;
		for (std::uint32_t i = 0; i < count; ++i) {
			std::uint32_t length{};
			if (!a_intfc->ReadRecordData(length) || length > 512) return false;
			SavedNode n;
			n.name.resize(length);
			if (a_intfc->ReadRecordData(n.name.data(), length) != length) return false;
			if (!a_intfc->ReadRecordData(n.rest)) return false;
			a_nodes.push_back(std::move(n));
		}
		return true;
	}

	void Load(SKSE::SerializationInterface* a_intfc)
	{
		std::unique_lock lock(g_lock);
		std::uint32_t type{}, version{}, length{};
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (type != kRecord || version != kVersion) continue;
			std::uint32_t count{};
			if (!a_intfc->ReadRecordData(count)) continue;
			for (std::uint32_t i = 0; i < count; ++i) {
				FormID oldID{}, newID{};
				std::vector<SavedNode> nodes;
				if (!ReadDoor(a_intfc, oldID, nodes)) break;
				if (a_intfc->ResolveFormID(oldID, newID)) g_mirrored[newID] = std::move(nodes);
			}
		}
	}

	// For doors whose 3D was created before the co-save had been read.
	void RestoreLoadedDoors()
	{
		std::unique_lock lock(g_lock);
		std::erase_if(g_mirrored, [](const auto& a_entry) {
			const auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(a_entry.first);
			return ref && DoorExclusion::IsExcluded(*ref);
		});
		for (const auto& [id, nodes] : g_mirrored) {
			auto ref = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
			if (!ref || g_doors.contains(id)) continue;
			if (auto root = ref->Get3D()) {
				SKSE::log::info("Restoring door {:08X} (after load)", id);
				Restore(*ref, root);
			}
		}
	}

	void Revert(SKSE::SerializationInterface*)
	{
		std::unique_lock lock(g_lock);
		g_tracking = false;
		g_index.clear();
		g_doors.clear();
		g_mirrored.clear();
	}
}

namespace DoorSwing
{
	bool IsSwingDoor(RE::NiAVObject* a_root) { return !AnimatedNodes(a_root).empty(); }

	std::vector<RE::NiAVObject*> AnimatedNodes(RE::NiAVObject* a_root) { return FindAnimatedNodes(a_root); }

	void OnPostLoadGame() { RestoreLoadedDoors(); }

	void Install()
	{
		WriteHook<ActivateHook>(RE::VTABLE_TESObjectDOOR[0]);
		WriteHook<Clone3DHook>(RE::VTABLE_TESObjectDOOR[0]);
		WriteHook<MultiTargetHook>(RE::VTABLE_NiMultiTargetTransformController[0]);
		WriteHook<SingleTargetHook>(RE::VTABLE_NiTransformController[0]);
		SKSE::log::info("Door direction hooks installed");
	}

	void RegisterSaving()
	{
		auto serialization = SKSE::GetSerializationInterface();
		serialization->SetUniqueID(kUniqueID);
		serialization->SetSaveCallback(Save);
		serialization->SetLoadCallback(Load);
		serialization->SetRevertCallback(Revert);
	}
}
