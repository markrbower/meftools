/* main_1_findEvents.cpp
Mark Bower
Yale University

Compilation:
make main_1

Usage:
./main_1 /Users/markbower/Library/CloudStorage/Dropbox/Documents/Concepts/2018_07_29_meftools/meftools/Analysis/meftools/tests/Data/CSC1.mef test_subject test_session


Result:
Finds sovereign peaks and persists them.

*/
#include <stdio.h>
#include <stdlib.h>
#include <string>

#include "AlgorithmSpecificFactory.h";
#include "analysisFindPeaks.h";

using namespace std;

int main(int argc, const char * argv[]) {
	cout << "Starting" << endl;

	AlgorithmSpecificFactory asf = AlgorithmSpecificFactory();
	cout << "ASF made." << endl;
	// Set any case- or run-specific variables here.
	// If set here, they will not be over-written in the Analysis constructor.
	asf.set( "analysisName", "findPeaks" );
	asf.set( "databaseName", "findPeaks" );
	asf.set( "filename", argv[1] );
	asf.set( "password", "blah" );
	asf.set( "subject", argv[2] );
	asf.set( "species", "rat" );
	asf.set( "experiment", argv[3] );
	asf.set( "collectionName", "testCollection" );
	asf.set( "collectionDate", "1970-01-01" );
	asf.set( "collectionPlace", "Yale" );
	asf.set( "source", "CSC1" );
        asf.set( "bufferCapacity", 1024 );
        asf.set( "signalType", "IIS" );
	cout << "Variables set." << endl;

	analysisFindPeaks peaks = analysisFindPeaks( asf );
	cout << "Analysis created." << endl;
	peaks.compute();

	// Begin testing
	// Check that events have been persisted in the "events" table




}

