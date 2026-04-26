#pragma once

namespace memoriadb
{
namespace storage
{

/**
 * @brief Defines the storage backend used by the system.
 *
 * This abstraction allows switching between:
 * - in-memory storage (Phase 1)
 * - file-backed persistent storage (Phase 1.5)
 *
 * Future extensions may include:
 * - distributed storage
 * - hybrid storage tiers
 */
enum class StorageMode
{
    InMemory,   // Non-persistent, in-memory append-only storage
    FileBacked  // Persistent, append-only file-backed storage
};

}  // namespace storage
}  // namespace memoriadb