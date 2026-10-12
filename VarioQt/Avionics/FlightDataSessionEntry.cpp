// Production Replay remains disabled until coherent frame delivery and the full
// worker/effect/recording-inactivity barrier are implemented (3B2.2/3B2.3).
bool canEnterProductionReplay()
{
    return false;
}
