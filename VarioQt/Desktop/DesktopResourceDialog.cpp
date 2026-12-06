#include "Desktop/DesktopResourceDialog.h"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

DesktopResourceDialog::DesktopResourceDialog(const DesktopSessionConfig &initialCfg, QWidget *parent)
    : QDialog(parent), mInitialConfig(initialCfg), mConfig(initialCfg)
{
    setWindowTitle(QStringLiteral("Simulator Resources & Session"));
    setMinimumWidth(640);

    auto *root = new QVBoxLayout(this);
    auto *form = new QFormLayout;

    auto *srcRow = new QHBoxLayout;
    mSourceType = new QComboBox(this);
    mSourceType->addItem(QStringLiteral("None"), QStringLiteral("none"));
    mSourceType->addItem(QStringLiteral("RAW (.log)"), QStringLiteral("raw"));
    mSourceType->addItem(QStringLiteral("IGC (.igc)"), QStringLiteral("igc"));
    mSourcePath = new QLineEdit(this);
    auto *srcBrowse = new QPushButton(QStringLiteral("Browse..."), this);
    auto *srcClear = new QPushButton(QStringLiteral("Clear"), this);
    mStartLine = new QSpinBox(this);
    mStartLine->setRange(0, 10000000);
    mStartLine->setPrefix(QStringLiteral("Line "));
    srcRow->addWidget(mSourceType);
    srcRow->addWidget(mSourcePath, 1);
    srcRow->addWidget(mStartLine);
    srcRow->addWidget(srcBrowse);
    srcRow->addWidget(srcClear);
    form->addRow(QStringLiteral("Flight Source:"), srcRow);

    connect(srcBrowse, &QPushButton::clicked, this, [this]() {
        const bool isIgc = mSourceType->currentData().toString() == QStringLiteral("igc");
        const QString filter = isIgc ? QStringLiteral("IGC Files (*.igc *.IGC);;All (*)")
                                     : QStringLiteral("RAW / NMEA (*.log *.nmea *.txt);;All (*)");
        const QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Select Flight Recording"), QDir::homePath(), filter);
        if (!p.isEmpty()) {
            mSourcePath->setText(p);
            if (mSourceType->currentData().toString() == QStringLiteral("none"))
                mSourceType->setCurrentIndex(p.endsWith(QStringLiteral(".igc"), Qt::CaseInsensitive) ? 2 : 1);
        }
    });
    connect(srcClear, &QPushButton::clicked, this, [this]() {
        mSourceType->setCurrentIndex(0);
        mSourcePath->clear();
        mStartLine->setValue(0);
    });

    addPathRow(QStringLiteral("UI Profile (.xml):"), mUiProfile, QStringLiteral("UI XML (*.xml);;All (*)"), false, form);
    addPathRow(QStringLiteral("Map & DEM (.mbtiles):"), mMbtiles, QStringLiteral("MBTiles (*.mbtiles);;All (*)"), false, form);
    addPathRow(QStringLiteral("Legacy HGT Dir:"), mHgtDir, QString(), true, form);
    addPathRow(QStringLiteral("Airspace (.txt):"), mAirspace, QStringLiteral("OpenAir (*.txt);;All (*)"), false, form);
    addPathRow(QStringLiteral("Waypoints:"), mWaypoints, QStringLiteral("Waypoints (*.wpt *.cup *.gpx *.txt);;All (*)"), false, form);
    addPathRow(QStringLiteral("Task (.mtk):"), mTask, QStringLiteral("Task (*.mtk);;All (*)"), false, form);

    root->addLayout(form);

    auto *sessBar = new QHBoxLayout;
    auto *loadBtn = new QPushButton(QStringLiteral("Load Session..."), this);
    auto *saveBtn = new QPushButton(QStringLiteral("Save Session..."), this);
    auto *restoreBtn = new QPushButton(QStringLiteral("Restore Last Valid"), this);
    auto *resetBtn = new QPushButton(QStringLiteral("Clear Optional"), this);
    sessBar->addWidget(loadBtn);
    sessBar->addWidget(saveBtn);
    sessBar->addWidget(restoreBtn);
    sessBar->addWidget(resetBtn);
    sessBar->addStretch(1);
    root->addLayout(sessBar);

    connect(loadBtn, &QPushButton::clicked, this, &DesktopResourceDialog::onLoadSession);
    connect(saveBtn, &QPushButton::clicked, this, &DesktopResourceDialog::onSaveSession);
    connect(restoreBtn, &QPushButton::clicked, this, &DesktopResourceDialog::onRestoreLast);
    connect(resetBtn, &QPushButton::clicked, this, &DesktopResourceDialog::onResetSession);

    mStatusLabel = new QLabel(this);
    mStatusLabel->setWordWrap(true);
    root->addWidget(mStatusLabel);

    auto *btnBar = new QHBoxLayout;
    auto *valBtn = new QPushButton(QStringLiteral("Validate"), this);
    auto *applyBtn = new QPushButton(QStringLiteral("Apply"), this);
    auto *cancelBtn = new QPushButton(QStringLiteral("Cancel"), this);
    btnBar->addStretch(1);
    btnBar->addWidget(valBtn);
    btnBar->addWidget(applyBtn);
    btnBar->addWidget(cancelBtn);
    root->addLayout(btnBar);

    connect(valBtn, &QPushButton::clicked, this, &DesktopResourceDialog::onValidate);
    connect(applyBtn, &QPushButton::clicked, this, &DesktopResourceDialog::onApply);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    loadFromConfig(initialCfg);
    onValidate();
}

void DesktopResourceDialog::addPathRow(const QString &label, QLineEdit *&editOut, const QString &filter, bool isDir, QFormLayout *form)
{
    auto *row = new QHBoxLayout;
    editOut = new QLineEdit(this);
    auto *browse = new QPushButton(QStringLiteral("Browse..."), this);
    auto *clear = new QPushButton(QStringLiteral("Clear"), this);
    row->addWidget(editOut, 1);
    row->addWidget(browse);
    row->addWidget(clear);
    form->addRow(label, row);

    connect(browse, &QPushButton::clicked, this, [this, editOut, filter, isDir]() {
        const QString p = isDir
            ? QFileDialog::getExistingDirectory(this, QStringLiteral("Select Directory"), QDir::homePath())
            : QFileDialog::getOpenFileName(this, QStringLiteral("Select File"), QDir::homePath(), filter);
        if (!p.isEmpty()) editOut->setText(p);
    });
    connect(clear, &QPushButton::clicked, editOut, &QLineEdit::clear);
}

void DesktopResourceDialog::loadFromConfig(const DesktopSessionConfig &cfg)
{
    const int idx = mSourceType->findData(cfg.flightSourceType);
    mSourceType->setCurrentIndex(idx >= 0 ? idx : 0);
    mSourcePath->setText(cfg.flightSourcePath);
    mStartLine->setValue(int(cfg.startLine));
    mUiProfile->setText(cfg.uiProfile);
    mMbtiles->setText(cfg.mbtilesPath);
    mHgtDir->setText(cfg.hgtDir);
    mAirspace->setText(cfg.airspacePath);
    mWaypoints->setText(cfg.waypointsPath);
    mTask->setText(cfg.taskPath);
}

DesktopSessionConfig DesktopResourceDialog::buildConfigFromUi() const
{
    DesktopSessionConfig cfg = mInitialConfig;
    cfg.flightSourceType = mSourceType->currentData().toString();
    cfg.flightSourcePath = mSourcePath->text().trimmed();
    cfg.startLine = mStartLine->value();
    cfg.uiProfile = mUiProfile->text().trimmed();
    cfg.mbtilesPath = mMbtiles->text().trimmed();
    cfg.hgtDir = mHgtDir->text().trimmed();
    cfg.airspacePath = mAirspace->text().trimmed();
    cfg.waypointsPath = mWaypoints->text().trimmed();
    cfg.taskPath = mTask->text().trimmed();
    return cfg;
}

void DesktopResourceDialog::onValidate()
{
    const auto rep = DesktopSession::validate(buildConfigFromUi());
    if (!rep.ok) {
        mStatusLabel->setStyleSheet(QStringLiteral("color: #b00020;"));
        mStatusLabel->setText(QStringLiteral("Validation failed:\n- ") + rep.errors.join(QStringLiteral("\n- ")));
    } else if (!rep.warnings.isEmpty()) {
        mStatusLabel->setStyleSheet(QStringLiteral("color: #9a6700;"));
        mStatusLabel->setText(QStringLiteral("Valid with warnings:\n- ") + rep.warnings.join(QStringLiteral("\n- ")));
    } else {
        mStatusLabel->setStyleSheet(QStringLiteral("color: #1a7f37;"));
        mStatusLabel->setText(QStringLiteral("All selected resources are valid."));
    }
}

void DesktopResourceDialog::onApply()
{
    const DesktopSessionConfig cfg = buildConfigFromUi();
    const auto rep = DesktopSession::validate(cfg);
    if (!rep.ok) {
        onValidate();
        QMessageBox::warning(this, QStringLiteral("Resource Validation Failed"), rep.errors.join(QStringLiteral("\n")));
        return;
    }
    QString err;
    bool needsRestart = false;
    if (!DesktopSession::applyToRuntime(cfg, mInitialConfig, needsRestart, err)) {
        QMessageBox::critical(this, QStringLiteral("Apply Failed"), err);
        return;
    }
    mConfig = cfg;
    mApplied = true;
    mNeedsRestart = needsRestart;
    accept();
}

void DesktopResourceDialog::onLoadSession()
{
    const QString p = QFileDialog::getOpenFileName(this, QStringLiteral("Load Simulation Session"), QDir::homePath(),
                                                   QStringLiteral("SIM Session (*.json);;All (*)"));
    if (p.isEmpty()) return;
    DesktopSessionConfig cfg;
    QString err;
    if (!DesktopSession::loadFromFile(p, cfg, err)) {
        QMessageBox::warning(this, QStringLiteral("Load Session Failed"), err);
        return;
    }
    loadFromConfig(cfg);
    onValidate();
}

void DesktopResourceDialog::onSaveSession()
{
    const QString p = QFileDialog::getSaveFileName(this, QStringLiteral("Save Simulation Session"), QDir::homePath(),
                                                   QStringLiteral("SIM Session (*.json);;All (*)"));
    if (p.isEmpty()) return;
    QString err;
    if (!DesktopSession::saveToFile(p, buildConfigFromUi(), err)) {
        QMessageBox::warning(this, QStringLiteral("Save Session Failed"), err);
    }
}

void DesktopResourceDialog::onRestoreLast()
{
    DesktopSessionConfig cfg;
    QString err;
    if (!DesktopSession::loadLastValid(cfg, err)) {
        QMessageBox::information(this, QStringLiteral("Restore Last Valid"), err);
        return;
    }
    loadFromConfig(cfg);
    onValidate();
}

void DesktopResourceDialog::onResetSession()
{
    DesktopSessionConfig cfg = mInitialConfig;
    cfg.mbtilesPath.clear();
    cfg.hgtDir.clear();
    cfg.airspacePath.clear();
    cfg.waypointsPath.clear();
    cfg.taskPath.clear();
    loadFromConfig(cfg);
    onValidate();
}
