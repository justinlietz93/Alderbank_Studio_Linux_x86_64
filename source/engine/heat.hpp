#pragma once
#include <algorithm>

namespace engine {
// Rates use the caller's energy-per-tick units. Both a source and a contact
// can limit transfer. A receiver may share its capacity across several contacts.
struct HeatReceiver {
    int capacity;
    int received=0;

    void contact(int emission,int conductance) {
        received+=std::min({emission,conductance,capacity-received});
    }
};

// Irreversible material change accumulates the received dose only up to its
// completion point. A source's identity, position and clock are not inputs.
inline int exposedForTick(int previous,const HeatReceiver& flux,int completion){
    return previous+std::min(completion-previous,flux.received);
}
} // namespace engine
