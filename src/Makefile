EASYLOCAL = ../../../EasyLocal/easylocal-3
FLAGS = -Wall -Wfatal-errors -Wno-deprecated-declarations -std=c++17 -O3 -DENHANCED
COMPOPTS = -I$(EASYLOCAL)/include $(FLAGS)
LINKOPTS = -lboost_program_options

OBJECT_FILES = CTT_Data.o CTT_Helpers.o CTT_Main.o
EXE_FILE = ctt.exe

$(EXE_FILE): $(OBJECT_FILES)
	g++ $(OBJECT_FILES) $(LINKOPTS) -o $(EXE_FILE)

CTT_Data.o: CTT_Data.cc CTT_Data.hh
	g++ -c $(COMPOPTS) CTT_Data.cc

CTT_Helpers.o: CTT_Helpers.cc CTT_Helpers.hh CTT_Data.hh
	g++ -c $(COMPOPTS) CTT_Helpers.cc

CTT_Main.o: CTT_Main.cc CTT_Helpers.hh CTT_Data.hh
	g++ -c $(COMPOPTS) CTT_Main.cc

clean:
	rm -f $(OBJECT_FILES) $(EXE_FILE)
