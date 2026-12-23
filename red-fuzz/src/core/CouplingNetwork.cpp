#include "CouplingNetwork.h"

#include <utility>

void CouplingNetwork::addResistor (Node a, Node b, double ohms)
{
    resistors[numResistors++] = { a, b, 1.0 / ohms };
}

void CouplingNetwork::addCapacitor (Node a, Node b, double farads)
{
    capacitors[numCapacitors++] = { a, b, farads, 0.0, 0.0 };
}

void CouplingNetwork::update (double sampleRate)
{
    // A capacitor carries conductance * v - history. At rest, history is conductance * v.
    for (std::size_t i = 0; i < numCapacitors; ++i)
    {
        auto& c = capacitors[i];
        const auto v = voltages[c.a] - voltages[c.b];
        const auto current = c.conductance * v - c.history;
        const auto conductance = 2.0 * c.farads * sampleRate;
        c.history = conductance * v - (c.conductance > 0.0 ? current : 0.0);
        c.conductance = conductance;
    }

    std::array<std::array<double, kNodes>, kNodes> g {};
    const auto stamp = [&g] (Node a, Node b, double conductance)
    {
        g[a][a] += conductance;
        g[b][b] += conductance;
        g[a][b] -= conductance;
        g[b][a] -= conductance;
    };
    for (std::size_t i = 0; i < numResistors; ++i)
        stamp (resistors[i].a, resistors[i].b, resistors[i].conductance);
    for (std::size_t i = 0; i < numCapacitors; ++i)
        stamp (capacitors[i].a, capacitors[i].b, capacitors[i].conductance);

    // Invert the inner part. It is diagonally dominant, so no pivoting is needed.
    std::array<std::array<double, kInner>, kInner> m {}, inverse {};
    for (std::size_t r = 0; r < kInner; ++r)
    {
        for (std::size_t c = 0; c < kInner; ++c)
            m[r][c] = g[inner1 + r][inner1 + c];
        if (m[r][r] == 0.0)
            m[r][r] = 1.0;  // Unused node.
        inverse[r][r] = 1.0;
    }
    for (std::size_t p = 0; p < kInner; ++p)
    {
        const auto scale = 1.0 / m[p][p];
        for (std::size_t c = 0; c < kInner; ++c)
        {
            m[p][c] *= scale;
            inverse[p][c] *= scale;
        }
        for (std::size_t r = 0; r < kInner; ++r)
        {
            const auto factor = m[r][p];
            if (r == p)
                continue;
            for (std::size_t c = 0; c < kInner; ++c)
            {
                m[r][c] -= factor * m[p][c];
                inverse[r][c] -= factor * inverse[p][c];
            }
        }
    }

    // A capacitor's history pushes current into node a and out of node b.
    const auto push = [this] (std::size_t capacitor, std::size_t node)
    {
        return (capacitors[capacitor].a == node ? 1.0 : 0.0) - (capacitors[capacitor].b == node ? 1.0 : 0.0);
    };

    for (std::size_t r = 0; r < kInner; ++r)
    {
        fromSource[r] = fromLoad[r] = 0.0;
        fromHistory[r].fill (0.0);
        for (std::size_t c = 0; c < kInner; ++c)
        {
            fromSource[r] -= inverse[r][c] * g[inner1 + c][source];
            fromLoad[r] -= inverse[r][c] * g[inner1 + c][load];
            for (std::size_t i = 0; i < numCapacitors; ++i)
                fromHistory[r][i] += inverse[r][c] * push (i, inner1 + c);
        }
    }

    ownSource = g[source][source];
    ownLoad = g[load][load];
    mutual = g[source][load];
    for (std::size_t r = 0; r < kInner; ++r)
    {
        ownSource += g[source][inner1 + r] * fromSource[r];
        ownLoad += g[load][inner1 + r] * fromLoad[r];
        mutual += g[source][inner1 + r] * fromLoad[r];
    }
    for (std::size_t i = 0; i < numCapacitors; ++i)
    {
        sourceWeights[i] = -push (i, source);
        loadWeights[i] = -push (i, load);
        for (std::size_t r = 0; r < kInner; ++r)
        {
            sourceWeights[i] += g[source][inner1 + r] * fromHistory[r][i];
            loadWeights[i] += g[load][inner1 + r] * fromHistory[r][i];
        }
    }
}

CouplingNetwork::Port CouplingNetwork::portAtSource (double loadVoltage) const
{
    auto offset = mutual * loadVoltage;
    for (std::size_t i = 0; i < numCapacitors; ++i)
        offset += sourceWeights[i] * capacitors[i].history;
    return { ownSource, offset };
}

CouplingNetwork::Port CouplingNetwork::portAtLoad (double sourceVoltage) const
{
    auto offset = mutual * sourceVoltage;
    for (std::size_t i = 0; i < numCapacitors; ++i)
        offset += loadWeights[i] * capacitors[i].history;
    return { ownLoad, offset };
}

void CouplingNetwork::advance (double sourceVoltage, double loadVoltage)
{
    voltages[source] = sourceVoltage;
    voltages[load] = loadVoltage;
    for (std::size_t r = 0; r < kInner; ++r)
    {
        auto v = fromSource[r] * sourceVoltage + fromLoad[r] * loadVoltage;
        for (std::size_t i = 0; i < numCapacitors; ++i)
            v += fromHistory[r][i] * capacitors[i].history;
        voltages[inner1 + r] = v;
    }

    for (std::size_t i = 0; i < numCapacitors; ++i)
    {
        auto& c = capacitors[i];
        c.history = 2.0 * c.conductance * (voltages[c.a] - voltages[c.b]) - c.history;
    }
}
