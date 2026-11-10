#ifndef AUDIOQUIESCENCE_H
#define AUDIOQUIESCENCE_H
#include <QtGlobal>
// Backend acknowledgement only. Complete never attests physical sound output.
struct AudioQuiescence {
    enum class State { None, Pending, Complete, Failed };
    quint64 request=0, generation=0;
    State state=State::None;
    bool held=false, logicalRetired=false;
    int backendError=0;
};
#endif
