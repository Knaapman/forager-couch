#pragma once
// Forced into both translation units of the meals fixture so the inline
// Decision check sees the same clock as its simulated GUI. Keep real
// Windows timing in the game and in every other namespace.
namespace coop::home {
inline unsigned long long decisionMillis=1000;
inline unsigned long long GetTickCount64() {return decisionMillis;}
}
