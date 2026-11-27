QT = concurrent core gui widgets
QT.core.CONFIG -= moc
CONFIG += c++latest warn_off
DEFINES += QT_NO_KEYWORDS
SOURCES = *.cpp
HEADERS = *.h
INCLUDEPATH += ../../include

windows:{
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
