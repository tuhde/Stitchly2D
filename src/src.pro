message("Entering src.pro")

TEMPLATE = subdirs

SUBDIRS = \
    libs \
    app

app.depends = libs

# Packaging builds skip the tests with: qmake6 ... CONFIG+=noTests
!noTests {
    SUBDIRS += test
    test.depends = libs
}
