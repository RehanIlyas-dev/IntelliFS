#pragma once

class Command
{
public:
    virtual ~Command() = default;

    virtual bool execute() = 0;
    virtual bool undo() = 0;
};