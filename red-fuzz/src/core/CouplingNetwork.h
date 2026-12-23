#pragma once

#include <array>
#include <cstddef>

// Resistors and capacitors joining two points whose voltages are known. Capacitors are integrated with the
// trapezoidal rule, so the network looks like plain resistors and current sources for the length of a sample.
class CouplingNetwork
{
public:
    // Terminals: ground, the driving side, the driven side, then up to three inner nodes.
    enum Node { ground, source, load, inner1, inner2, inner3 };

    // The current flowing into the network at one side, as conductance * (that side's voltage) + offset.
    struct Port { double conductance, offset; };

    void addResistor (Node a, Node b, double ohms);
    void addCapacitor (Node a, Node b, double farads);
    void setResistor (std::size_t index, double ohms) { resistors[index].conductance = 1.0 / ohms; }

    // Call after changing any part or the sample rate. Keeps the charge on the capacitors.
    void update (double sampleRate);

    Port portAtSource (double loadVoltage) const;
    Port portAtLoad (double sourceVoltage) const;

    // Moves on by one sample, once both voltages are settled.
    void advance (double sourceVoltage, double loadVoltage);

    double voltageAt (Node node) const { return voltages[node]; }

private:
    static constexpr std::size_t kInner = 3, kNodes = 6, kMaxParts = 6, kMaxCapacitors = 3;

    struct Resistor { Node a, b; double conductance; };
    struct Capacitor { Node a, b; double farads, conductance, history; };

    std::array<Resistor, kMaxParts> resistors {};
    std::array<Capacitor, kMaxCapacitors> capacitors {};
    std::size_t numResistors = 0, numCapacitors = 0;

    std::array<double, kNodes> voltages {};

    // With the inner nodes eliminated, port current = own * v + mutual * (other v) + sum (weight * history).
    double ownSource = 0.0, ownLoad = 0.0, mutual = 0.0;
    std::array<double, kMaxCapacitors> sourceWeights {}, loadWeights {};

    // Inner node voltages = fromSource * vs + fromLoad * vl + sum (fromHistory * history).
    std::array<double, kInner> fromSource {}, fromLoad {};
    std::array<std::array<double, kMaxCapacitors>, kInner> fromHistory {};
};
