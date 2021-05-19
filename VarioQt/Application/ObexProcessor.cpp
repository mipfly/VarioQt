#include "ObexProcessor.h"

#include "Utils/FileUtils.h"
#include "Application/VarioQSettings.h"
#include "ApplicationManager.h"

#include <QDir>
#include <QDebug>

ObexProcessor::ObexProcessor()
{
    FileUtils::remove(basePath+"/*");
    connect(&mProcessTimer,&QTimer::timeout,this,&ObexProcessor::processFiles);
    mProcessTimer.start(5000);
}

void ObexProcessor::processFiles()
{
    QDir dir(basePath);
    QStringList files = dir.entryList();
    foreach (QString file, files) {
        //check if the file isn't still downloading
        if(file == "." || file == "..")continue;
        if(!FileUtils::inUse(basePath+"/"+file))
        {
            QFileInfo fi(basePath+"/"+file);
            QString ext = fi.suffix();
            if(ext == "mbtiles")
            {
                emit fileReceivedMsg(tr("Map received"));
                FileUtils::move(basePath+"/"+file,"/mnt/mipfly/maps");
            }
            if(ext == "txt")
            {
                emit fileReceivedMsg(tr("Airspace received"));
                FileUtils::move(basePath+"/"+file,"/mnt/mipfly/airspace");
            }
            if(ext == "wpt")
            {
                emit fileReceivedMsg(tr("Waypoints received"));
                FileUtils::move(basePath+"/"+file,"/mnt/mipfly/waypointFiles");
            }
            if(ext == "xctsk")
            {
                //create dir if it doesn't exist
                system("mkdir /mnt/mipfly/taskFiles");
                emit fileReceivedMsg(tr("*.xctsk received"));
                FileUtils::move(basePath+"/"+file,"/mnt/mipfly/taskFiles");
            }
            if(ext == "qm")
            {
                emit fileReceivedMsg(tr("*.qm received"));
                FileUtils::move(basePath+"/"+file,"/mnt/mipfly/languages");
                VarioQSettings settings;
                QString language = settings.value("language","english.qm").toString();
                ApplicationManager::instance().translator.load("languages/"+language);
            }

            FileUtils::remove(basePath+"/"+file);
        }
        else
        {
            qDebug()<<"File is still downloading";
        }
    }
}
