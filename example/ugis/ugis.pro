QT = concurrent core gui widgets
QT.core.CONFIG -= moc
CONFIG += c++2b warn_off
DEFINES += QT_NO_KEYWORDS
SOURCES = $$files(*.cpp) $$files(map/*.cpp) $$files(tree/*.cpp)
HEADERS = $$files(*.h) $$files(map/*.h) $$files(tree/*.h)
INCLUDEPATH += $$PWD/../../include

windows:{
QMAKE_CXXFLAGS_CXX2B = -std:c++23
QMAKE_CXXFLAGS += -EHsc -bigobj -MP2
LIBS += \
  -L$$(LIB)\
  -lgdal_i\
  -ljpeg\
  -llibcurl_imp\
  -llibmysql\
  -llibpng16\
  -llibpq\
  -lodbc32\
  -lspatialite_i\
  -lsqlite3_i
reset.commands = rmdir /s /q debug release
reset.depends = distclean
QMAKE_EXTRA_TARGETS += reset
}

unix:!macx {
QMAKE_CXXFLAGS_GNUCXX2B = -std=gnu++23
CONFIG += link_pkgconfig
PKGCONFIG += \
  gdal \
  libcurl \
  libjpeg \
  libpng \
  libpq \
  mysqlclient \
  odbc \
  spatialite \
  sqlite3 \
  tbb
}
