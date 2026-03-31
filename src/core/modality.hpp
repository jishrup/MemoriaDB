#pragma once

namespace memoriadb
{
namespace core
{

/**
 * @brief Enumerates the logical content modalities supported by MemoriaDB.
 *
 * This identifies what kind of content a ContentRecord represents.
 */
enum class Modality
{
    Text = 0,
    Document,
    Image,
    Audio,
    Video,
    VideoSegment,
    Multimodal,
    Structured
};

}  // namespace core
}  // namespace memoriadb