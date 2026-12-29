message("Entering stitchly2d.pro")

# File with common stuff for whole project
include(../../../common.pri)

QT += core gui widgets network xml printsupport svg multimedia

TARGET = stitchly2d
TEMPLATE = app
DESTDIR = bin
MOC_DIR = moc
OBJECTS_DIR = obj
RCC_DIR = rcc
UI_DIR = uic

include(stitchly2d.pri)

include(translations.pri)

include(warnings.pri)

# precompiled headers clash with the BUILD_REVISION define, thus disable here
CONFIG -= precompile_header

macx {
    ICON = $$PWD/../../../share/icons/stitchly2d.icns
    QMAKE_TARGET_BUNDLE_PREFIX = io.github.tuhde
}
win32: RC_ICONS = $$PWD/../../../share/icons/stitchly2d.ico

DVCS_HESH=$$FindBuildRevision()
DEFINES += "BUILD_REVISION=$${DVCS_HESH}"

unix:!macx {
    QMAKE_RPATHDIR += $$[QT_INSTALL_LIBS]
    isEmpty(PREFIX): PREFIX = /usr/local
    target.path = $$PREFIX/bin
    INSTALLS += target

    # Menu entry, icon and software center description
    desktop.path = $$PREFIX/share/applications
    desktop.files = $$PWD/../../../share/stitchly2d/stitchly2d.desktop
    icon.path = $$PREFIX/share/icons/hicolor/scalable/apps
    icon.files = $$PWD/../../../share/icons/stitchly2d.svg
    iconpng.path = $$PREFIX/share/icons/hicolor/256x256/apps
    iconpng.files = $$PWD/../../../share/icons/stitchly2d.png
    metainfo.path = $$PREFIX/share/metainfo
    metainfo.files = $$PWD/../../../share/stitchly2d/io.github.tuhde.Stitchly2D.metainfo.xml
    INSTALLS += desktop icon iconpng metainfo
}

# Static libraries. Several of them refer to each other, so link them as a group.
LIBNAMES = vmcp tools vtools vwidgets vformat vpatterndb fervor ifc vmisc vgeometry vlayout qmuparser vpropertyexplorer vobj vdxf stitchload stitchcore yarnui
unix:!macx: LIBS += -Wl,--start-group
for(lib, LIBNAMES) {
    LIBS += -L$$OUT_PWD/../../libs/$${lib}/$${DESTDIR}/ -l$${lib}
    INCLUDEPATH += $$PWD/../../libs/$${lib}
    DEPENDPATH += $$PWD/../../libs/$${lib}
    PRE_TARGETDEPS += $$OUT_PWD/../../libs/$${lib}/$${DESTDIR}/$${LIB_PREFIX}$${lib}.$${LIB_SUFFIX}
}
INCLUDEPATH += $$OUT_PWD/../../libs/vtools/$${UI_DIR} # for UI files of vtools
unix:!macx: LIBS += -Wl,--end-group

# xerces library (Linux: system package; macOS and Windows: found through CPATH/LIBRARY_PATH resp. INCLUDE/LIB)
LIBS += $$XERCES_LIBS
