#pragma once

#include <stdexcept>
#include <string>

enum class ErrorKind
{
    None,
    DiskFull,
    DuplicateName,
    InvalidPath,
    PermissionDenied,
    NotFound,
    CorruptState,
    Generic
};

class FileSystemException : public std::runtime_error
{
public:
    explicit FileSystemException(ErrorKind kind, const std::string &message)
        : std::runtime_error(message), kind_(kind)
    {
    }

    ErrorKind kind() const
    {
        return kind_;
    }

private:
    ErrorKind kind_;
};

class DiskFullException final : public FileSystemException
{
public:
    explicit DiskFullException(const std::string &message)
        : FileSystemException(ErrorKind::DiskFull, message)
    {
    }
};

class DuplicateNameException final : public FileSystemException
{
public:
    explicit DuplicateNameException(const std::string &message)
        : FileSystemException(ErrorKind::DuplicateName, message)
    {
    }
};

class InvalidPathException final : public FileSystemException
{
public:
    explicit InvalidPathException(const std::string &message)
        : FileSystemException(ErrorKind::InvalidPath, message)
    {
    }
};

class PermissionDeniedException final : public FileSystemException
{
public:
    explicit PermissionDeniedException(const std::string &message)
        : FileSystemException(ErrorKind::PermissionDenied, message)
    {
    }
};

inline const char *errorKindName(ErrorKind kind)
{
    switch (kind)
    {
        case ErrorKind::None:
            return "None";
        case ErrorKind::DiskFull:
            return "DiskFull";
        case ErrorKind::DuplicateName:
            return "DuplicateName";
        case ErrorKind::InvalidPath:
            return "InvalidPath";
        case ErrorKind::PermissionDenied:
            return "PermissionDenied";
        case ErrorKind::NotFound:
            return "NotFound";
        case ErrorKind::CorruptState:
            return "CorruptState";
        case ErrorKind::Generic:
            return "Generic";
    }

    return "Generic";
}
