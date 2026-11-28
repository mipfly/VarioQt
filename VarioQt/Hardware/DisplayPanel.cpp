#include "Hardware/DisplayPanel.h"

#include "Application/VarioQSettings.h"

namespace DisplayPanel {

DisplayPanelType configuredPanel()
{
    static const DisplayPanelType panel =
            parsePanel(VarioQSettings().value(PanelKey, QStringLiteral("mono")));
    return panel;
}

float configuredNeutralWhite()
{
    static const float neutral =
            parseNeutralWhite(VarioQSettings().value(NeutralWhiteKey, 1.0));
    return neutral;
}

} // namespace DisplayPanel
