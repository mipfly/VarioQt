#include "DynamicUi.h"

#include "Application/VarioQSettings.h"
#include <QFile>
#include <QXmlStreamReader>
#include <QDebug>

#include "Ui/Utils/UiElementDescriptor.h"

#include "Ui/Boxes/Boxes.h"
#include "Ui/Boxes/AvgGndSpeedBox.h"
#include "Avionics/LiveXcSession.h"
#include <QCoreApplication>

#include "Ui/VarioScale.h"
#include "Ui/Compass.h"
#include "Ui/Navi.h"
#include "Ui/PpgDial.h"
#include "Ui/Battery.h"
#include "Ui/BatteryGraphic.h"
#include "Ui/BatteryPercent.h"
#include "Ui/Utils/BatteryWidgetXml.h"
#include "GlobalDefines.h"
#include "Ui/GpsStatus.h"
#include "Ui/BnepStatus.h"
#include "Ui/TermalCentering.h"
#include "Airspace/AirspaceManager.h"
#include "Ui/ThermalFft.h"
#include "Ui/ThermalCenterFft.h"
#include "Ui/MapPlot.h"
#include "Ui/AirspacePlot.h"
#include "Ui/TaskPlot.h"
#include "Ui/TrianglePlot.h"
#include "Ui/FanetPlusPlot.h"
#include "Ui/TrafficList.h"
#include "Ui/AltitudePlot.h"
#include "Ui/Gpsstat.h"
#include "Application/ApplicationManager.h"
#include "Avionics/TermalingDetectorManager.h"
#include "Ui/Utils/BoxColourScheme.h"
#include "Ui/Utils/DisplayColors.h"
#include "Ui/Utils/NumericTrigger.h"

namespace {
bool parseBoxTypography(UiElementDescriptor &descriptor, const QString &fontId, const QString &layoutId)
{
    using Font = UiElementDescriptor::NumericFont;
    using Layout = UiElementDescriptor::ValueLayout;
    Font font = Font::Legacy;
    if (fontId == "roboto-condensed-bold") font = Font::RobotoCondensedBold;
    else if (fontId == "barlow-condensed-bold") font = Font::BarlowCondensedBold;
    else if (fontId == "dejavu-condensed-bold") font = Font::DejaVuCondensedBold;
    else if (fontId != "legacy") return false;

    Layout layout = Layout::Legacy;
    if (layoutId == "centered-inline-unit") layout = Layout::CenteredInlineUnit;
    else if (layoutId != "legacy") return false;

    if (font != Font::Legacy && layout == Layout::Legacy) return false;
    // Assign both only after validation; invalid input retains complete legacy defaults.
    descriptor.numericFont = font;
    descriptor.valueLayout = layout;
    return true;
}

// M7D.1 MagicBox colour attributes, in UiElementDescriptor order, followed by
// the M7D numeric trigger attributes (indices 4-9).
const char *const BoxColourAttributes[] = {"captionFg", "captionBg", "valueFg", "valueBg",
                                           "trigger", "triggerThreshold",
                                           "triggerCaptionFg", "triggerCaptionBg", "triggerValueFg", "triggerValueBg"};
const char *const CompassColourAttributes[] = {"waypointColor", "optimizedColor", "thermalColor", "windColor"};
const char *const VarioScaleColourAttributes[] = {"climbColor", "sinkColor", "maxColor", "avgColor", "minColor"};
const char *const ThermalColourAttributes[] = {"strongClimbColor", "trailColor", "strongClimbThreshold"};
const char *const NaviColourAttributes[] = {"waypointColor", "optimizedColor", "thermalColor", "windColor", "gliderColor"};
const char *const AirspaceColourAttributes[] = {"violationColor", "airspaceColor", "gliderColor"};
const char *const FanetColourAttributes[] = {"trafficAboveColor", "gliderColor"};
const char *const MapColourAttributes[] = {"gliderColor"};
const char *const TaskPlotColourAttributes[] = {"waypointColor", "trailColor"};
const char *const TrianglePlotColourAttributes[] = {"triangleColor", "trailColor"};
const char *const AltitudePlotColourAttributes[] = {"trailColor"};

// Attribute values as read (null when absent).
QStringList attributesForNames(const QXmlStreamAttributes &attribs, const char *const *names, int count)
{
    QStringList values;
    for (int i = 0; i < count; ++i) {
        const QString name = QLatin1String(names[i]);
        values << (attribs.hasAttribute(name) ? attribs.value(name).toString() : QString());
    }
    return values;
}

QStringList boxColourAttributes(const QXmlStreamAttributes &attribs)
{
    return attributesForNames(attribs, BoxColourAttributes, int(sizeof(BoxColourAttributes) / sizeof(BoxColourAttributes[0])));
}

QStringList compassColourAttributes(const QXmlStreamAttributes &attribs)
{
    return attributesForNames(attribs, CompassColourAttributes, int(sizeof(CompassColourAttributes) / sizeof(CompassColourAttributes[0])));
}

QStringList varioScaleColourAttributes(const QXmlStreamAttributes &attribs)
{
    return attributesForNames(attribs, VarioScaleColourAttributes, int(sizeof(VarioScaleColourAttributes) / sizeof(VarioScaleColourAttributes[0])));
}

QStringList thermalColourAttributes(const QXmlStreamAttributes &attribs)
{
    return attributesForNames(attribs, ThermalColourAttributes, int(sizeof(ThermalColourAttributes) / sizeof(ThermalColourAttributes[0])));
}

QStringList naviColourAttributes(const QXmlStreamAttributes &attribs)
{
    return attributesForNames(attribs, NaviColourAttributes, int(sizeof(NaviColourAttributes) / sizeof(NaviColourAttributes[0])));
}

QStringList extraPlotColourAttributes(const QXmlStreamAttributes &attribs)
{
    return attributesForNames(attribs, AirspaceColourAttributes, 3)
        + attributesForNames(attribs, FanetColourAttributes, 2)
        + attributesForNames(attribs, MapColourAttributes, 1)
        + attributesForNames(attribs, TaskPlotColourAttributes, 2)
        + attributesForNames(attribs, TrianglePlotColourAttributes, 2)
        + attributesForNames(attribs, AltitudePlotColourAttributes, 1);
}

// Valid names set their role; absent or invalid ones leave it Unset.
// Returns false when a present value is not one of the four names.
bool parseColourRoles(UiElementDescriptor::BoxColour *const roles[4], const QStringList &values, int first, bool &any)
{
    bool valid = true;
    for (int i = 0; i < 4 && first + i < values.size(); ++i) {
        const QString &value = values.at(first + i);
        if (value.isNull()) continue;
        *roles[i] = BoxColours::parse(value);
        if (*roles[i] == UiElementDescriptor::BoxColour::Unset) valid = false;
        else any = true;
    }
    return valid;
}

// Returns false when any present colour or trigger attribute is invalid. An
// unsupported trigger or an absent/invalid threshold disables the trigger;
// trigger roles without a usable trigger are ignored.
bool parseBoxColours(UiElementDescriptor &descriptor, const QStringList &values)
{
    using Trigger = UiElementDescriptor::NumericTrigger;
    UiElementDescriptor::BoxColour *const roles[] = {&descriptor.captionFg, &descriptor.captionBg,
                                                     &descriptor.valueFg, &descriptor.valueBg};
    UiElementDescriptor::BoxColour *const triggerRoles[] = {&descriptor.triggerCaptionFg, &descriptor.triggerCaptionBg,
                                                            &descriptor.triggerValueFg, &descriptor.triggerValueBg};
    bool any = false, anyTrigger = false;
    bool valid = parseColourRoles(roles, values, 0, any);

    const QString trigger = values.value(4), threshold = values.value(5);
    if (!trigger.isNull()) {
        descriptor.trigger = NumericTrigger::parseKind(trigger);
        if (descriptor.trigger == Trigger::None) valid = false;
        else if (threshold.isNull() || !NumericTrigger::parseThreshold(threshold, descriptor.triggerThreshold)) {
            descriptor.trigger = Trigger::None;
            valid = false;
        }
    } else if (!threshold.isNull()) valid = false;
    if (!parseColourRoles(triggerRoles, values, 6, anyTrigger)) valid = false;
    if (descriptor.trigger == Trigger::None) {
        if (anyTrigger) valid = false;
        for (auto *role : triggerRoles) *role = UiElementDescriptor::BoxColour::Unset;
        anyTrigger = false;
    }

    if (any || anyTrigger) descriptor.colourPanel = DisplayPanel::configuredPanel();
    return valid;
}

bool parseCompassColours(UiElementDescriptor &descriptor, const QStringList &values)
{
    UiElementDescriptor::BoxColour *const roles[] = {&descriptor.waypointColor, &descriptor.optimizedColor,
                                                     &descriptor.thermalColor, &descriptor.windColor};
    bool any = false;
    return parseColourRoles(roles, values, 0, any);
}

bool parseVarioScaleColours(UiElementDescriptor &descriptor, const QStringList &values)
{
    UiElementDescriptor::BoxColour *const roles[] = {&descriptor.climbColor, &descriptor.sinkColor,
                                                     &descriptor.maxColor, &descriptor.avgColor};
    bool any = false;
    bool valid = parseColourRoles(roles, values, 0, any);
    UiElementDescriptor::BoxColour *const minRole[] = {&descriptor.minColor};
    const QString minVal = values.value(4);
    if (!minVal.isNull()) {
        *minRole[0] = BoxColours::parse(minVal);
        if (*minRole[0] == UiElementDescriptor::BoxColour::Unset) valid = false;
    }
    return valid;
}

bool parseColourList(UiElementDescriptor::BoxColour *const roles[], int count, const QStringList &values)
{
    bool valid = true;
    for (int i = 0; i < count && i < values.size(); ++i) {
        const QString &v = values.at(i);
        if (v.isNull()) continue;
        *roles[i] = BoxColours::parse(v);
        if (*roles[i] == UiElementDescriptor::BoxColour::Unset) valid = false;
    }
    return valid;
}

bool parseThermalColours(UiElementDescriptor &descriptor, const QStringList &values)
{
    UiElementDescriptor::BoxColour *const roles[] = {&descriptor.strongClimbColor, &descriptor.trailColor};
    bool valid = parseColourList(roles, 2, values);
    const QString thresholdStr = values.value(2);
    if (!thresholdStr.isNull()) {
        double parsed = 1.0;
        if (NumericTrigger::parseThreshold(thresholdStr, parsed) && parsed >= 0.0) {
            descriptor.strongClimbThreshold = parsed;
        } else {
            descriptor.strongClimbThreshold = 1.0;
            valid = false;
        }
    }
    return valid;
}

bool parseNaviColours(UiElementDescriptor &descriptor, const QStringList &values)
{
    UiElementDescriptor::BoxColour *const roles[] = {&descriptor.waypointColor, &descriptor.optimizedColor,
                                                     &descriptor.thermalColor, &descriptor.windColor,
                                                     &descriptor.gliderColor};
    return parseColourList(roles, 5, values);
}
}

DynamicUi::DynamicUi(QWidget* parentWidget, QObject *parent) : QObject(parent)
{
    mParent = parentWidget;
}

void DynamicUi::hideElements()
{
    foreach(BasicUiElement *el, mUiElements)
    {
        if (auto *battery = dynamic_cast<BatteryGraphic *>(el)) battery->retire();
        if (auto *battery = dynamic_cast<BatteryPercent *>(el)) battery->retire();
        el->hide();
        el->deleteLater();
    }
    mFocusable = false;
    mOtherFocusable = false;
    mAirspaceFocusable = false;
    taskPlot = nullptr;
    trianglePlot = nullptr;
    mUiElements.clear();
}

int DynamicUi::actualPage() const
{
    return mActualPage;
}

void DynamicUi::setActualPage(int actualPage) {
    cancelAutomaticThermalNavigation();
    mActualPage = actualPage;
}

void DynamicUi::bindThermalDetector(TermalingDetectorManager &detector)
{
    if (mThermalDetector == &detector) return;
    if (mThermalDetector) disconnect(mThermalDetector, nullptr, this, nullptr);
    clearThermalPageState();
    mThermalDetector = &detector;
    connect(&detector, &TermalingDetectorManager::termalingStart, this, &DynamicUi::activateTermal);
    connect(&detector, &TermalingDetectorManager::termalingStop, this, &DynamicUi::deactivateTermal);
    connect(&detector, &TermalingDetectorManager::automaticPageStateInvalidated,
            this, &DynamicUi::clearThermalPageState);
    connect(&detector, &QObject::destroyed, this, [this] {
        mThermalDetector = nullptr;
        clearThermalPageState();
    });
    if (detector.termalingActiveDetectEnable() && detector.active()) activateTermal();
}

void DynamicUi::clearThermalPageState()
{
    mThermalActive = false;
    mManualThermalOverride = false;
    mPendingThermalEntry = false;
    mPendingThermalReturn = false;
    mReturnToPageBefore = false;
    mAutomaticThermalPage = -1;
}

void DynamicUi::cancelAutomaticThermalNavigation()
{
    mManualThermalOverride = true;
    mPendingThermalEntry = false;
    mPendingThermalReturn = false;
    mReturnToPageBefore = false;
    mAutomaticThermalPage = -1;
}

void DynamicUi::activateTermal()
{
    if (!mThermalDetector || !mThermalDetector->termalingActiveDetectEnable()
            || !mThermalDetector->active()) return;
    if (!mThermalActive) {
        mThermalActive = true;
        mManualThermalOverride = false;
    }
    mPendingThermalReturn = false;
    if (mManualThermalOverride) return;
    // Re-entry before a deferred return retains the original owner/page.
    if (mReturnToPageBefore && mActualPage == mAutomaticThermalPage) {
        mPendingThermalEntry = false;
        return;
    }
    mPendingThermalEntry = true;
    reconcileThermalPage();
}

/* The satellite view is not part of any layout, so paging cannot reach it and
   cannot leave it either: button 4 is what brings the instrument back to the
   page it came from. */
void DynamicUi::activateGpsStatus()
{
    cancelAutomaticThermalNavigation();
    if(mActualPage < 100)
        mPageBeforeSpecial = mActualPage;

    mActualPage = static_cast<int>(SpecialPages::GpsStatusPage);
    showPage(SpecialPages::GpsStatusPage);
}

void DynamicUi::deactivateTermal()
{
    if (mThermalDetector && mThermalDetector->active()) return; // obsolete stop cannot end a newer cycle
    mThermalActive = false;
    mPendingThermalEntry = false;
    if (mReturnToPageBefore && !mManualThermalOverride) mPendingThermalReturn = true;
    reconcileThermalPage();
}

void DynamicUi::reconcileThermalPage()
{
    if (!mThermalDetector || !mThermalDetector->termalingActiveDetectEnable()) {
        clearThermalPageState();
        return;
    }
    if (!mThermalDetector->active()) mPendingThermalEntry = false;
    else mPendingThermalReturn = false;
    if (mManualThermalOverride || (!mPendingThermalEntry && !mPendingThermalReturn)) return;
    if (mFunctionSet || !ApplicationManager::instance().isActiveWidget(mParent) || mActualPage >= 100) return;
    if (mPendingThermalEntry) {
        scanHead();
        mPendingThermalEntry = false;
        if (mTermalPage < 1 || mActualPage == mTermalPage) return;
        mPageBeforeAutoChange = mActualPage;
        mAutomaticThermalPage = mTermalPage;
        mReturnToPageBefore = true;
        mActualPage = mTermalPage;
        showPage(mActualPage);
        return;
    }
    mPendingThermalReturn = false;
    const bool ownsReturn = mReturnToPageBefore && mActualPage == mAutomaticThermalPage;
    mReturnToPageBefore = false;
    mAutomaticThermalPage = -1;
    if (ownsReturn && mPageBeforeAutoChange >= 1 && mPageBeforeAutoChange <= mPages
            && mActualPage != mPageBeforeAutoChange) {
        mActualPage = mPageBeforeAutoChange;
        showPage(mActualPage);
    }
}

void DynamicUi::scanHead()
{
    QString savedUi = uiFile();

    QFile xmlFile("ui/"+savedUi);
    if (!xmlFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    QXmlStreamReader xmlReader(&xmlFile);

    bool deviceTagFound = false;
    bool inHead = false;
    bool parsedLandscape = ApplicationManager::instance().landscapeMode();
    int parsedVersion = mVersion;
    int parsedPages = mPages;
    UiColorMode parsedColorMode = UiColorMode::Legacy;

    // Locate the thermal assistant while we are already walking the file, so
    // activateTermal() can switch to wherever this layout actually puts it.
    // "ThermalPlot" and "TermalCentering" are two names for the same widget.
    int pageIndex = 0;
    int parsedTermalPage = -1;

    //Parse the XML until we reach end of it
    while(!xmlReader.atEnd() && !xmlReader.hasError()) {
        // Read next element
        QXmlStreamReader::TokenType token = xmlReader.readNext();
        //If token is just StartDocument - go to next
        if(token == QXmlStreamReader::StartDocument) {
            continue;
        }
        if(token == QXmlStreamReader::EndElement) {
            if(xmlReader.name() == "head") inHead = false;
            continue;
        }
        //If token is StartElement - read it
        if(token == QXmlStreamReader::StartElement) {

            if(xmlReader.name() == "head") {
                inHead = true;
                continue;
            }

            if(xmlReader.name() == "page") {
                pageIndex++;
                continue;
            }

            if(xmlReader.name() == "ui") {
                if(parsedTermalPage < 0)
                {
                    const QString uiType = xmlReader.attributes().value("type").toString();
                    if(uiType == "ThermalPlot" || uiType == "TermalCentering")
                        parsedTermalPage = pageIndex;
                }
                continue;
            }

            if(xmlReader.name() == "version") {
                parsedVersion = xmlReader.readElementText().toInt();
                continue;
            }

            if(xmlReader.name() == "pages") {
                parsedPages = xmlReader.readElementText().toInt();
                continue;
            }

            if(xmlReader.name() == "device") {
                deviceTagFound = true;
                QString device = xmlReader.readElementText();
                parsedLandscape = (device == "400x300");
                continue;
            }

            if(inHead && xmlReader.name() == "colorMode") {
                const QString rawMode = xmlReader.readElementText();
                bool ok = false;
                parsedColorMode = UiColorPolicy::parse(rawMode, ok);
                if (!ok && mColourWarnings < 8) {
                    ++mColourWarnings;
                    qWarning("DynamicUi: invalid colorMode '%s'; using legacy (at most 8 warnings per DynamicUi instance)",
                             qPrintable(rawMode));
                }
                continue;
            }
        }
    }

    if (xmlReader.hasError()) {
        qWarning("DynamicUi: XML error in '%s'; preserving previous layout and colorMode", qPrintable(savedUi));
        return;
    }

    // No <device> tag → default to portrait (vertical layout).
    if (!deviceTagFound) parsedLandscape = false;
    if (ApplicationManager::instance().landscapeMode() != parsedLandscape)
        ApplicationManager::instance().setLandscapeMode(parsedLandscape);

    mVersion = parsedVersion;
    mPages = parsedPages;
    mTermalPage = parsedTermalPage;
    mColorMode = parsedColorMode;
    DisplayColors::setUiColorMode(mColorMode);

    mHeadScanned = true;
    qDebug()<<"DynamicUi: layout"<<savedUi<<"has"<<mPages<<"pages, thermal assistant on page"<<mTermalPage;
}

void DynamicUi::removeFocusFromElements()
{
    mFunctionSet = false;
    emit unFocus();
    reconcileThermalPage();
}

void DynamicUi::focusElement()
{
    if (mFocusable)
    {
        emit focus();
        mFunctionSet = true;
    }
    if(trianglePlot != nullptr)
        emit showFAIMenu(trianglePlot);
    if(taskPlot != nullptr)
        emit showNavMenu(taskPlot);
}

void DynamicUi::keyNext()
{
    /*Predefined pages, not included in ui.xml file, activated from menu, id > 99*/
    if (closeSpecialPage()) return;

    if(!mFunctionSet)
    {
        cancelAutomaticThermalNavigation();
        scanHead();
        mActualPage++;
        if(mActualPage>mPages)
            mActualPage = 1;

        mReturnToPageBefore = false;
        showPage(mActualPage);
    }
    else emit shortPressed(2);
}

void DynamicUi::keyPrew()
{
    /*Predefined pages, not included in ui.xml file, activated from menu, id > 99*/
    if (closeSpecialPage()) return;

    if(!mFunctionSet)
    {
        cancelAutomaticThermalNavigation();
        scanHead();
        mActualPage--;
        if(mActualPage<=0)
            mActualPage = mPages;

        mReturnToPageBefore = false;
        showPage(mActualPage);
    }
    else emit shortPressed(1);
}

/* A page opened from the menu is left again by any key. Button 4 is the one
   advertised, but being stuck on a page with no way back is far worse than a
   stray press changing the view, so all four get you out. The page returned to
   is the one the menu was opened from, unless the layout has since changed
   under it -- a shorter layout, for instance -- in which case page 1. */
bool DynamicUi::closeSpecialPage()
{
    if(mActualPage < 100)
        return false;

    cancelAutomaticThermalNavigation();
    mActualPage = (mPageBeforeSpecial >= 1 && mPageBeforeSpecial <= mPages)
                  ? mPageBeforeSpecial : 1;
    showPage(mActualPage);
    return true;
}

void DynamicUi::keyEnter()
{
    if(closeSpecialPage())
        return;

    /* Button 4 turns zoom mode on and off for every map -- mFocusable is set
       only by the plots that zoom in place. The focus is emitted directly
       rather than through focusElement(), which would also open the task or
       FAI menu when one of those plots shares the page. */
    if(mFocusable)
    {
        if(mFunctionSet)
        {
            mFunctionSet = false;
            removeFocusFromElements();
        }
        else if(mAirspaceFocusable && !mOtherFocusable
                && AirspaceManager::instance().airspaceThread._p == nullptr)
        {
            /* The airspace plot is the only map here and no airspace is loaded:
               zoom mode would show nothing while buttons 2/3 stopped changing
               pages, which looked like a hang. Stay out of it. */
        }
        else
        {
            emit focus();
            mFunctionSet = true;
        }
        return;
    }

    showPage(mActualPage);
}

void DynamicUi::keyF()
{
    if(closeSpecialPage())
        return;

    // On an airspace page, the F key (btn 1) opens the airspace menu directly.
    if(mAirspaceFocusable)
    {
        emit showAirspaceMenu();
        return;
    }

    /* The task and FAI plots keep their own menu on button 1. They are
       focusable too now, so this has to come before the guard below or the
       menus would be unreachable. */
    if(trianglePlot != nullptr)
    {
        emit showFAIMenu(trianglePlot);
        return;
    }
    if(taskPlot != nullptr)
    {
        emit showNavMenu(taskPlot);
        return;
    }

    // Maps zoom from button 4 now, so button 1 is left alone on their pages.
    if(mFocusable)
        return;

    if(mFunctionSet)
    {
        mFunctionSet = false;
        removeFocusFromElements();
    }
    else
    {
        //try to focus element
        focusElement();
    }
}

void DynamicUi::showPage(int pageNumber)
{
    hideElements();
    QString savedUi = uiFile();

    if(savedUi != mOldUi)
    {
        mOldUi = savedUi;
        scanHead();
    }

    // This load owns its immutable buffer and reader. Do not retain the entire
    // document after page creation (the old device-backed reader was unowned).
    QFile pageFile("ui/"+savedUi);
    QFile* xmlFile = &pageFile;
    if (!xmlFile->open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    const QByteArray xmlBytes = xmlFile->readAll();
    const auto batteryAdmission = BatteryWidgetXml::inspect(xmlBytes, pageNumber,
            ApplicationManager::instance().landscapeMode());
    QXmlStreamReader pageReader(xmlBytes);
    QXmlStreamReader* xmlReader = &pageReader;

    int qmlPageIndex = 0;
    //Parse the XML until we reach end of it
    while(!xmlReader->atEnd() && !xmlReader->hasError()) {
        // Read next element
        QXmlStreamReader::TokenType token = xmlReader->readNext();
        //qDebug()<<xmlReader->name();
        //If token is just StartDocument - go to next
        if(token == QXmlStreamReader::StartDocument) {
            continue;
        }
        //If token is StartElement - read it
        if(token == QXmlStreamReader::StartElement) {

            if(xmlReader->name() == "page") {
                qmlPageIndex++;
                if(qmlPageIndex == pageNumber)
                {
                    while(!xmlReader->atEnd() && !xmlReader->hasError()) {
                        // Read next element
                        token = xmlReader->readNext();
                        if(token == QXmlStreamReader::EndElement)
                        {
                            if(xmlReader->name() == "page")
                            {
                                //page is done. return
                                xmlReader->clear();
                                xmlFile->close();
                            }
                        }
                        if(token == QXmlStreamReader::StartElement)
                        {
                            if(xmlReader->name() == "ui")
                            {
                                //read attributes
                                QXmlStreamAttributes attribs = xmlReader->attributes();
                                const QString batteryType = attribs.value("type").toString();
                                if (BatteryWidgetXml::isBatteryType(batteryType)) {
                                    const auto admitted = batteryAdmission.nodes.constFind(xmlReader->characterOffset());
                                    if (admitted == batteryAdmission.nodes.constEnd()
                                            || admitted->type != batteryType
                                            || !BatteryWidgetSupport::viewportValid(*mParent, admitted->geometry)) {
                                        if (mBatteryWarnings < 8) {
                                            ++mBatteryWarnings;
                                            qWarning() << "Battery XML widget rejected" << batteryType;
                                        }
                                        continue;
                                    }
                                    BasicUiElement *element = nullptr;
                                    if (batteryType == QLatin1String("BatteryGraphic")) {
                                        auto *battery = new BatteryGraphic(mParent);
                                        battery->move(admitted->geometry.topLeft());
                                        battery->bindRuntime();
                                        element = battery;
                                    } else {
                                        auto *battery = new BatteryPercent(mParent);
                                        battery->move(admitted->geometry.topLeft());
                                        battery->bindRuntime();
                                        element = battery;
                                    }
                                    mUiElements.append(element);
                                    continue;
                                }
                                bool widthOk=false, heightOk=false;
                                const int width=attribs.value("width").toInt(&widthOk);
                                const int height=attribs.value("height").toInt(&heightOk);

                                showElement(attribs.value("type").toString(),
                                            attribs.value("x").toInt(),
                                            attribs.value("y").toInt(),
                                            width,
                                            height,
                                            attribs.value("zoom").toInt(),
                                            attribs.value("title").toString(),
                                            attribs.value("border").toInt(),
                                            attribs.value("size").toInt(),
                                            attribs.value("unit").toString(),
                                            attribs.value("hideUnit").toInt(),
                                            attribs.value("extra1").toString(),
                                            attribs.value("extra2").toString(),
                                            attribs.hasAttribute("numericFont") ? attribs.value("numericFont").toString() : QStringLiteral("legacy"),
                                            attribs.hasAttribute("valueLayout") ? attribs.value("valueLayout").toString() : QStringLiteral("legacy"),
                                            attribs.hasAttribute("showWindSpeed") ? attribs.value("showWindSpeed").toString() : QStringLiteral("false"),
                                            widthOk && heightOk,
                                            attribs.hasAttribute("centerSymbol") ? attribs.value("centerSymbol").toString() : QStringLiteral("current"),
                                            attribs.hasAttribute("windIndicator"), attribs.value("windIndicator").toString(),
                                            boxColourAttributes(attribs) + compassColourAttributes(attribs)
                                                + varioScaleColourAttributes(attribs) + thermalColourAttributes(attribs)
                                                + naviColourAttributes(attribs) + extraPlotColourAttributes(attribs)
                                            );
                            }
                        }
                    }
                }
                else continue;
            }
        }
    }

    //close reader and flush file
    xmlReader->clear();
    xmlFile->close();
}

void DynamicUi::showPage(DynamicUi::SpecialPages page)
{
    /* Predefined pages are not defined in xml file */
    hideElements();

    // Full screen, whichever way round the instrument is.
    const bool landscape = ApplicationManager::instance().landscapeMode();
    const int pageWidth  = landscape ? LCD_HEIGHT : LCD_WIDTH;
    const int pageHeight = landscape ? LCD_WIDTH  : LCD_HEIGHT;

    switch (page) {
    case SpecialPages::GpsStatusPage:
        showElement("GpsStat", 0, 0, pageWidth, pageHeight, 0, "", false, 0, "", 0, "", "");
        break;
    case SpecialPages::TaskStatusPage:
        //showElement("TaskStatusPage",0, 0, 240, 320, 0, "", false, 0, "", 0,"","");
        break;
    default:
        break;
    }
}

QString DynamicUi::uiFile()
{
    VarioQSettings settings;
    QString uiFile = settings.value("Ui/uiFileName","default.xml").toString();
    return uiFile;
}

void DynamicUi::setUiFile(QString uiFileName)
{
    VarioQSettings settings;
    settings.setValue("Ui/uiFileName",uiFileName);
}

void DynamicUi::showElement(QString type, int x, int y, int width, int height, int zoom, QString title, bool border, int size, QString unit, int hideUnit, QString extra1, QString extra2,
                            QString numericFont, QString valueLayout, QString showWindSpeed, bool naviDimensionsParsed, QString centerSymbol,
                            bool windIndicatorPresent, QString windIndicator, const QStringList &boxColours)
{
    Q_UNUSED ( zoom )
    Q_UNUSED ( extra1 )
    Q_UNUSED ( extra2 )
    if(size<14)size=14;

    UiElementDescriptor descriptor;
    descriptor.possition = QPoint(x,y);
    descriptor.with = width;
    descriptor.height = height;
    descriptor.border = border;
    descriptor.caption = title;
    descriptor.valueHeight = size;
    descriptor.unit = unit;
    descriptor.hideUnit = hideUnit;
    descriptor.extra1 = extra1;
    descriptor.extra2 = extra2;

    if (!parseBoxTypography(descriptor, numericFont, valueLayout) && mTypographyWarnings < 8) {
        ++mTypographyWarnings;
        qWarning("DynamicUi: invalid Box typography; using legacy font/layout (at most 8 warnings per DynamicUi instance)");
    }
    descriptor.colourPanel = DisplayPanel::configuredPanel();
    descriptor.colorMode = mColorMode;
    if (!parseBoxColours(descriptor, boxColours.mid(0, 10)) && mColourWarnings < 8) {
        ++mColourWarnings;
        qWarning("DynamicUi: invalid Box colour or trigger attribute ignored (at most 8 warnings per DynamicUi instance)");
    }
    if (type == QLatin1String("Compass") && !parseCompassColours(descriptor, boxColours.mid(10, 4)) && mColourWarnings < 8) {
        ++mColourWarnings;
        qWarning("DynamicUi: invalid Compass colour attribute ignored (at most 8 warnings per DynamicUi instance)");
    }
    if ((type == QLatin1String("Vario") || type == QLatin1String("VarioScale"))
            && !parseVarioScaleColours(descriptor, boxColours.mid(14, 5)) && mColourWarnings < 8) {
        ++mColourWarnings;
        qWarning("DynamicUi: invalid VarioScale colour attribute ignored (at most 8 warnings per DynamicUi instance)");
    }
    if ((type == QLatin1String("TermalCentering") || type == QLatin1String("ThermalPlot"))
            && !parseThermalColours(descriptor, boxColours.mid(19, 3)) && mColourWarnings < 8) {
        ++mColourWarnings;
        qWarning("DynamicUi: invalid ThermalPlot colour/threshold attribute ignored (at most 8 warnings per DynamicUi instance)");
    }
    if (type == QLatin1String("Navi") && !parseNaviColours(descriptor, boxColours.mid(22, 5)) && mColourWarnings < 8) {
        ++mColourWarnings;
        qWarning("DynamicUi: invalid Navi colour attribute ignored (at most 8 warnings per DynamicUi instance)");
    }
    if ((type == QLatin1String("AirspacePlot") || type == QLatin1String("AirSpacePlot"))) {
        UiElementDescriptor::BoxColour *const roles[] = {&descriptor.violationColor, &descriptor.airspaceColor, &descriptor.gliderColor};
        if (!parseColourList(roles, 3, boxColours.mid(27, 3)) && mColourWarnings < 8) {
            ++mColourWarnings;
            qWarning("DynamicUi: invalid AirSpacePlot colour attribute ignored (at most 8 warnings per DynamicUi instance)");
        }
    }
    if (type == QLatin1String("FanetPlusPlot")) {
        UiElementDescriptor::BoxColour *const roles[] = {&descriptor.trafficAboveColor, &descriptor.gliderColor};
        if (!parseColourList(roles, 2, boxColours.mid(30, 2)) && mColourWarnings < 8) {
            ++mColourWarnings;
            qWarning("DynamicUi: invalid FanetPlusPlot colour attribute ignored (at most 8 warnings per DynamicUi instance)");
        }
    }
    if (type == QLatin1String("MapPlot")) {
        UiElementDescriptor::BoxColour *const roles[] = {&descriptor.gliderColor};
        if (!parseColourList(roles, 1, boxColours.mid(32, 1)) && mColourWarnings < 8) {
            ++mColourWarnings;
            qWarning("DynamicUi: invalid MapPlot colour attribute ignored (at most 8 warnings per DynamicUi instance)");
        }
    }
    if (type == QLatin1String("TaskPlot")) {
        UiElementDescriptor::BoxColour *const roles[] = {&descriptor.waypointColor, &descriptor.trailColor};
        if (!parseColourList(roles, 2, boxColours.mid(33, 2)) && mColourWarnings < 8) {
            ++mColourWarnings;
            qWarning("DynamicUi: invalid TaskPlot colour attribute ignored (at most 8 warnings per DynamicUi instance)");
        }
    }
    if (type == QLatin1String("TrianglePlot")) {
        UiElementDescriptor::BoxColour *const roles[] = {&descriptor.triangleColor, &descriptor.trailColor};
        if (!parseColourList(roles, 2, boxColours.mid(35, 2)) && mColourWarnings < 8) {
            ++mColourWarnings;
            qWarning("DynamicUi: invalid TrianglePlot colour attribute ignored (at most 8 warnings per DynamicUi instance)");
        }
    }
    if (type == QLatin1String("AltitudePlot") || type == QLatin1String("VerticalPlotUI")) {
        UiElementDescriptor::BoxColour *const roles[] = {&descriptor.trailColor};
        if (!parseColourList(roles, 1, boxColours.mid(37, 1)) && mColourWarnings < 8) {
            ++mColourWarnings;
            qWarning("DynamicUi: invalid AltitudePlot colour attribute ignored (at most 8 warnings per DynamicUi instance)");
        }
    }

    BasicUiElement *el = nullptr;

    if(type == "BoxGndSpeed" || type == "GndSpeedBox")
    {
        el = new GndSpeedBox(descriptor,mParent);
    }
    if(type == "avgGndSpeed" || type == "AvgGndSpeedBox")
    {
        el = new AvgGndSpeedBox(descriptor,mParent);
    }
    if(type == "AvgXCSpeed" || type == "avgXCSpeed")
    {
        auto *box = new BasicSpeedBox(descriptor,mParent);
        box->bindLiveXcSession(QCoreApplication::instance()->findChild<LiveXcSession *>("live-xc-session"));
        el = box;
    }
    if(type == "Vario" || type == "VarioScale")
    {
        el = new VarioScale(descriptor,mParent);
    }
    if(type == "Navi")
    {
        if (!Navi::supportsCenterSymbol(centerSymbol) || (windIndicatorPresent && !Navi::supportsWindIndicator(windIndicator))
            || !naviDimensionsParsed || !Navi::supportsSize(QSize(width,height))
            || (showWindSpeed != "false" && showWindSpeed != "true")) {
            if (mNaviWarnings < 8) {
                ++mNaviWarnings;
                qWarning("DynamicUi: invalid Navi dimensions/mode; skipping element (at most 8 warnings per DynamicUi instance)");
            }
            return;
        }
        auto *navi = new Navi(width==150 ? Navi::FixedSize::Px150 : Navi::FixedSize::Px175,mParent);
        navi->move(x,y);
        navi->setShowWindSpeed(showWindSpeed=="true");
        navi->setCenterSymbol(centerSymbol);
        if (windIndicatorPresent) navi->setWindIndicator(windIndicator);
        navi->setIndicatorColours(descriptor);
        navi->bindRuntime();
        el = navi;
    }
    if(type == "Compass")
    {
        el = new Compass(descriptor,mParent);
    }
    if(type == "CBoxGlide" || type == "GlideBox")
    {
        el = new GlideBox(descriptor,mParent);
    }
    if(type == "BoxAltitude" || type == "GpsHeightBox")
    {
        el = new GpsHeightBox(descriptor,mParent);
    }
    if(type == "MslHeightBox")
    {
        el = new MslHeightBox(descriptor,mParent);
    }
    if(type == "PpgDial")
    {
        el = new PpgDial(descriptor,mParent);
    }
    if(type == "Battery")
    {
        el = new Battery(descriptor,mParent);
    }
    if(type == "CurrentTimeBox" || type=="BoxCrtTime")
    {
        el = new CurrentTimeBox(descriptor,mParent);
    }
    if(type=="BoxCrtTimeShort")
    {
        descriptor.extra1 = "HH:mm";
        el = new CurrentTimeBox(descriptor,mParent);
    }
    if(type == "ElapsedTimeBox" || type=="BoxElapsed")
    {
        el = new ElapsedTimeBox(descriptor,mParent);
    }
    if(type=="BoxElapsedShort")
    {
        descriptor.extra1 = "HH:mm";
        el = new ElapsedTimeBox(descriptor,mParent);
    }
    if(type == "TakeoffHeightDifferenceBox" || type == "CBoxHDiff")
    {
        el = new TakeoffHeightDifferenceBox(descriptor,mParent);
    }
    if(type == "ThermalDistanceBox" || type == "LblDistThermal")
    {
        el = new ThermalDistanceBox(descriptor,mParent);
    }
    if(type == "AvgClimbBox" || type == "BoxAvgClimb")
    {
        el = new AvgClimbBox(descriptor,mParent);
    }
    if(type == "AvgTotalClimbBox" || type == "avgClimb")
    {
        el = new AvgTotalClimbBox(descriptor,mParent);
    }
    if(type == "AvgTotalSinkBox" || type == "avgSink")
    {
        el = new AvgTotalSinkBox(descriptor,mParent);
    }
    if(type == "TakeoffDistanceBox" || type == "LblDistStart")
    {
        el = new TakeoffDistanceBox(descriptor,mParent);
    }
    if(type == "AglHeightBox" || type == "CBoxAGL")
    {
        el = new AglHeightBox(descriptor,mParent);
    }
    if(type == "GpsStatus" || type == "GPSBox")
    {
        el = new GpsStatus(descriptor,mParent);
    }
    if(type == "BnepStatus" || type == "BNEPBox")
    {
        el = new BnepStatus(descriptor,mParent);
    }
    if(type == "TermalCentering" || type == "ThermalPlot")
    {
        el = new TermalCentering(descriptor,mParent);
    }
    if(type == "ThermalFft" || type == "ThermalFFT")
    {
        el = new ThermalFft(descriptor,mParent);
    }
    if(type == "ThermalCenterFft" || type == "ThermalCenterFFT")
    {
        el = new ThermalCenterFft(descriptor,mParent);
    }
    if(type == "OlcDistance3TpBox" || type == "dist3Tp")
    {
        el = new OlcDistance3TpBox(descriptor,mParent);
    }
    if(type == "TaskWpDistanceBox" || type == "distWp")
    {
        el = new TaskWpDistanceBox(descriptor,mParent);
    }
    if(type == "TaskWpCenterDistanceBox" || type == "distWpCenter")
    {
        el = new TaskWpCenterDistanceBox(descriptor,mParent);
    }
    if(type == "TaskGoalDistanceBox" || type == "distGoal")
    {
        el = new TaskGoalDistanceBox(descriptor,mParent);
    }
    if(type == "TaskFlownDistanceBox" || type == "distTFlown")
    {
        el = new TaskFlownDistanceBox(descriptor,mParent);
    }
    if(type == "TaskTpRadiusBox" || type == "tpRadius")
    {
        el = new TaskTpRadiusBox(descriptor,mParent);
    }
    if(type == "TaskWpGlideBox" || type == "glideWp")
    {
        el = new TaskWpGlideBox(descriptor,mParent);
    }
    if(type == "TaskGoalGlideBox" || type == "glideGoal")
    {
        el = new TaskGoalGlideBox(descriptor,mParent);
    }
    if(type == "TaskWpHeightBox" || type == "heightWp")
    {
        el = new TaskWpHeightBox(descriptor,mParent);
    }
    if(type == "TaskGoalHeightBox" || type == "heightGoal")
    {
        el = new TaskGoalHeightBox(descriptor,mParent);
    }
    if(type == "TaskTimeGateBox" || type == "timeGate")
    {
        el = new TaskTimeGateBox(descriptor,mParent);
    }
    if(type == "TaskElapsedTimeBox" || type == "elapsedTime")
    {
        el = new TaskElapsedTimeBox(descriptor,mParent);
    }
    if(type == "TaskAverageSpeedBox" || type == "avgTSpeed")
    {
        el = new TaskAverageSpeedBox(descriptor,mParent);
    }
    if(type == "TaskSSSSpeedBox" || type == "speedSSS")
    {
        el = new TaskSSSSpeedBox(descriptor,mParent);
    }
    if(type == "AltitudePlot" || type == "VerticalPlotUI")
    {
        el = new AltitudePlot(descriptor,mParent);
    }
    if(type == "TaskActiveWpBox" || type == "BoxActiveWaypoint")
    {
        el = new TaskActiveWpBox(descriptor,mParent);
    }
    if(type == "PilotNameBox" || type == "LblPilot")
    {
        el = new PilotNameBox(descriptor,mParent);
    }
    if(type == "TrueAirSpeedBox" || type == "tas")
    {
        el = new TrueAirSpeedBox(descriptor,mParent);
    }
    if(type == "HeadWindBox" || type == "headwind")
    {
        el = new HeadWindBox(descriptor,mParent);
    }
    if(type == "MapPlot")
    {
        el = new MapPlot(descriptor,mParent);
        connect(this,&DynamicUi::focus,static_cast<MapPlot*>(el),&MapPlot::focus);
        connect(this,&DynamicUi::unFocus,static_cast<MapPlot*>(el),&MapPlot::unfocus);
        connect(this,&DynamicUi::shortPressed,static_cast<MapPlot*>(el),&MapPlot::shortPress);
        mFocusable = true;
        mOtherFocusable = true;
    }
    if(type == "AirspacePlot" || type == "AirSpacePlot")
    {
        el = new AirSpacePlot(descriptor,mParent);
        connect(this,&DynamicUi::focus,static_cast<AirSpacePlot*>(el),&AirSpacePlot::focus);
        connect(this,&DynamicUi::unFocus,static_cast<AirSpacePlot*>(el),&AirSpacePlot::unfocus);
        connect(this,&DynamicUi::shortPressed,static_cast<AirSpacePlot*>(el),&AirSpacePlot::shortPress);
        mFocusable = true;
        mAirspaceFocusable = true;
    }

    if(type == "TrianglePlot")
    {
        el = new TrianglePlot(descriptor,mParent);
        connect(this,&DynamicUi::focus,static_cast<TrianglePlot*>(el),&TrianglePlot::focus);
        connect(this,&DynamicUi::unFocus,static_cast<TrianglePlot*>(el),&TrianglePlot::unfocus);
        connect(this,&DynamicUi::shortPressed,static_cast<TrianglePlot*>(el),&TrianglePlot::shortPress);
        trianglePlot = el;
        mFocusable = true;
        mOtherFocusable = true;
    }

    if(type == "TaskPlot")
    {
        el = new TaskPlot(descriptor,mParent);
        connect(this,&DynamicUi::focus,static_cast<TaskPlot*>(el),&TaskPlot::focus);
        connect(this,&DynamicUi::unFocus,static_cast<TaskPlot*>(el),&TaskPlot::unfocus);
        connect(this,&DynamicUi::shortPressed,static_cast<TaskPlot*>(el),&TaskPlot::shortPress);
        taskPlot = el;
        mFocusable = true;
        mOtherFocusable = true;
    }

    if(type == "GpsStat")
    {
        el = new GpsStat(descriptor,mParent);
        el->hide();
        el->show();
    }

    if(type == "FanetPlusPlot")
    {
        el = new FanetPlusPlot(descriptor,mParent);
    }

    if(type == "TrafficList")
    {
        el = new TrafficList(descriptor,mParent);
    }

    if(el != nullptr)
    {
        mUiElements.append(el);
    }
}
