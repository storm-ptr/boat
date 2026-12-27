CXXFLAGS=-std:c++23 -EHsc -bigobj -O2 -W3 -WX -Wv:18 -D_CRT_SECURE_NO_WARNINGS $(CXXFLAGS)
EXECUTABLE=run.exe
INCLUDE=..\include\;$(INCLUDE)
JOBS=powershell -NoProfile "[Math]::Max(1, [int](Get-CimInstance Win32_Processor | Measure-Object NumberOfCores -Sum).Sum -shr 1)"
LIBS=gdal_i.lib jpeg.lib libcurl_imp.lib libmysql.lib libpng16.lib libpq.lib odbc32.lib spatialite_i.lib sqlite3_i.lib
OBJECTS=$(SOURCES:.cpp=.obj)
SOURCES=*.cpp

all: $(SOURCES) $(EXECUTABLE)

$(EXECUTABLE): $(OBJECTS)
	$(CXX) /Fe:$(EXECUTABLE) $(OBJECTS) $(LIBS)

.cpp.obj::
	@for /f %j in ('$(JOBS)') do $(CXX) -c -MP%j $(CXXFLAGS) $<

test: all
	$(EXECUTABLE) --log_level=unit_scope

reset:
	del *.obj $(EXECUTABLE) drop.*
