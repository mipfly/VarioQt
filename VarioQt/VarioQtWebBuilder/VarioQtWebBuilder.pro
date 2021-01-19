#-------------------------------------------------
#
# Project created by QtCreator 2021-01-19T15:11:34
#
#-------------------------------------------------

QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = VarioQtWebBuilder
TEMPLATE = app

# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS
INCLUDEPATH += ../

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0


SOURCES += \
        main.cpp \
        mainwebbuilderwindow.cpp \
    ../Ui/MagicBox.cpp \
    ../Ui/Utils/PixelStr.cpp \
    ../Ui/Utils/UiElementDescriptor.cpp \
    ../Ui/BasicUiElement.cpp \
    ../fonts/Arial14h.c \
    ../fonts/Arial15h.c \
    ../fonts/Arial16h.c \
    ../fonts/Arial18h.c \
    ../fonts/Arial19h.c \
    ../fonts/Arial22h.c \
    ../fonts/Arial24h.c \
    ../fonts/Arial29h.c \
    ../fonts/Arial32h.c \
    ../fonts/Arial34h.c \
    ../fonts/Arial37h.c

HEADERS += \
        mainwebbuilderwindow.h \
    ../Ui/MagicBox.h \
    ../Ui/Utils/fonttables.h \
    ../Ui/Utils/PixelStr.h \
    ../Ui/Utils/UiElementDescriptor.h \
    ../Ui/BasicUiElement.h

FORMS += \
        mainwebbuilderwindow.ui \
