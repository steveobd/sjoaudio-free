#pragma once

class ITubeActivitySource
{
public:
    virtual ~ITubeActivitySource() = default;

    // 0 is idle, 1 is fully driven. Safe to call from any thread.
    virtual float getTubeActivity() const = 0;
};
