#pragma once

namespace credit {
// A top-up is a single external deposit. A payment can combine the active
// token (including previous change) with up to eight such reserves.
constexpr int maxTender=1000;
constexpr int maxTopUp=100;
inline bool topUp(int amount) { return amount>=1 && amount<=maxTopUp; }
}
