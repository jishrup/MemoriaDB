#pragma once

#include <string>
#include <utility>

namespace memoriadb
{
namespace core
{

/**
 * @brief Enumerates generic status codes used across MemoriaDB.
 */
enum class StatusCode
{
    Ok = 0,
    InvalidArgument,
    NotFound,
    AlreadyExists,
    InternalError,
    Unimplemented
};

/**
 * @brief Lightweight status object for returning success or failure.
 *
 * Phase 1 uses a simple status representation.
 * This can be extended later with richer diagnostics if needed.
 */
class Status
{
public:
    /**
     * @brief Constructs an OK status.
     */
    Status()
        : code_(StatusCode::Ok),
          message_()
    {
    }

    /**
     * @brief Constructs a status with code and message.
     *
     * @param code Status code.
     * @param message Human readable status message.
     */
    Status(StatusCode code, std::string message)
        : code_(code),
          message_(std::move(message))
    {
    }

    /**
     * @brief Creates an OK status.
     *
     * @return Status OK status object.
     */
    static Status Ok()
    {
        return Status();
    }

    /**
     * @brief Returns whether the status represents success.
     *
     * @return true if status is OK.
     * @return false otherwise.
     */
    bool IsOk() const
    {
        return code_ == StatusCode::Ok;
    }

    /**
     * @brief Returns the status code.
     *
     * @return StatusCode Stored status code.
     */
    StatusCode GetCode() const
    {
        return code_;
    }

    /**
     * @brief Returns the status message.
     *
     * @return const std::string& Stored human readable message.
     */
    const std::string& GetMessage() const
    {
        return message_;
    }

private:
    StatusCode code_;      // Machine readable status code.
    std::string message_;  // Human readable status or error message.
};

}  // namespace core
}  // namespace memoriadb