#include "Style.h"

#if JUCE_WINDOWS
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
#endif

namespace fd17
{

bool prefersReducedMotion()
{
#if JUCE_WINDOWS
    BOOL animates = TRUE;
    return SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &animates, 0) && ! animates;
#else
    return false;
#endif
}

} // namespace fd17
