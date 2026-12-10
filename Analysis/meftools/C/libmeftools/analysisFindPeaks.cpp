/* analysisFindPeaks.cpp

Implements MEFanalysis interface to find peaks in MEF data.

Mark R. Bower
Yale University
*/
#include <string>
#include <iostream>

#include "meftools_types.h"
#include "MEFinfo.h"
#include "MEFiter.h"
#include "MEFconts.h"
#include "MEFanalysis.h"
#include "CircularBuffer.h"
#include "CircularBufferMEF.h"
#include "CircularBufferMEF_allPeaks.h"
#include "analysisFindPeaks.h"
#include "DatabaseAccessor.h"
#include <kfr/base.hpp>
#include <kfr/dft.hpp>
#include <kfr/dsp/iir_design.hpp>
#include <kfr/io/python_plot.hpp>

vector<int> decomp_mef( string f, long long s0, long long s1, string p );

using namespace std;

analysisFindPeaks::analysisFindPeaks( AlgorithmSpecificFactory asf_ ) {
	cout << "analysisFindPeaks constructor." << endl;
	asf = &asf_;
	// Defaults (Put test file names and values here)
	// Anything passed in via "asf->" will be not be changed here.
	// These are defaults for testing that users should always specify prior to this.
        asf->set( "filename", "/Users/markbower/Library/CloudStorage/Dropbox/Documents/Concepts/2018_07_29_meftools/meftools/Analysis/meftools/tests/Data/CSC1.mef" );
        asf->set( "password", "blah" );
        asf->set( "subject", "testSubject" );
        asf->set( "experiment", "testSession" );
        asf->set( "bufferCapacity", 1024 );
        asf->set( "signalType", "IIS" );
	cout << "Testing defaults set." << endl;
	// These are more universal defaults, that still can be pre-written causing any of these to be ignored.
        asf->set( "bufferStartTime", 0 );
        asf->set( "bufferStepTime", 33 );
	cout << "Variable values set." << endl;
	asf->setAnalysisName( "findPeaks" );
	// The circular buffer should be returned as a CircularBuffer,
	// even though the Factory created a CircularBufferMEF_findPeaks.
	// Does this mean that EVERY analysis will share this exact code?!
	cout << "getting" << endl;
	circbuf = (CircularBufferMEF_allPeaks*)(asf->getCircularBuffer());
	info    = asf->getMEFinfo();
	cout << "analysisFindPeaks: MEFinfo returned." << endl;
	vector<int> tmpvec = (*info).getDiscontinuities();
	cout << "analysisFindPeaks: discontinuity size: " << tmpvec.size() << endl;
	conts   = asf->getMEFconts();
	cout << "analysisFindPeaks: getting the DatabaseAccessor." << endl;
	dba     = asf->getDatabaseAccessor();
	cout << "analysisFindPeaks: done with creating objects." << endl;
	// Prepare the database to receive events. Store the required IDs for later use.
	map<string,string> reqs_ = {  	{"subjects_name", asf->get("subject") },
					{"subjects_species", asf->get("species")},
					{"experiments_name", asf->get("experiment")},
					{"events_label", asf->get("signalType")},
					{"collections_name", asf->get("collectionName")},
					{"collections_date", asf->get("collectionDate")},
					{"collections_place", asf->get("collectionPlace")},
					{"sources_name", asf->get("source")}
				  };
	reqs = reqs_;
	cout << "analysisFindPeaks: collections_place: " << reqs["collections_place"] << endl;
	// eventsIDs is currently defined in the .h file, but should be more general.
	cout << "Preparing for events." << endl;
	eventsIDs = asf->prepareForEvents( reqs );
	cout << "Done." << endl;
}

analysisFindPeaks::analysisFindPeaks( CaseSpecificVariables csv_, AlgorithmSpecificVariables asv_, MEFinfo info_, MEFconts conts_, CircularBuffer cb_ ) {
	csv = csv_;
	asv = asv_;
	conts = &conts_;
	info = &info_;

	cout << "Sampling Frequency: " << info->getHeader().sampling_frequency << endl;

	const char* npi = "NPI";
	DatabaseAccessor dba_ = DatabaseAccessor( npi );

    	dba_.runSQL("create database if not exists NPI;");
    	dba_.runSQL("use NPI;");

    	dba_.runSQL("drop table if exists peaks;");

    	dba_.runSQL("create table peaks (subject varchar(64), session varchar(64), time bigint, peakValue double, waveform varchar(2048));" );

	cout << "Database table created." << endl;
}

void analysisFindPeaks::compute() {
// Use MEFconts to supply contiguous sequences
	char charArray[20];
	map<long long, map<string,string>> peaks;
	list<map<string,string>> insertThese;
	list<map<string,string>> constraints;
	map<string,string> entry;
	map<string,string> constraint;
	entry["name"] = reqs["subjects_name"];
	int MySQLbufferLimit = 1000;
        long long stepSize = info->getStepSize();
	CircularBufferMEF_allPeaks* rawbuf = (CircularBufferMEF_allPeaks*)(circbuf->duplicate());

	// KFR filtering
	kfr::zpk filt_lo = kfr::iir_lowpass(kfr::butterworth(5), 6000, 30000 );
	kfr::zpk filt_hi = kfr::iir_highpass(kfr::butterworth(5), 600, 30000 );
	// Convert to second-order sections
	kfr::iir_params<double> params_lo = kfr::to_sos<double>(filt_lo);
	kfr::iir_params<double> params_hi = kfr::to_sos<double>(filt_hi);

        // Iterate through the given section, find peaks, blackout, then store.
        cout << "AFP: starting cont loop" << endl;
	while ( conts->hasNext() ) {
            cout << "AFP: in a cont. Getting MEFiter." << endl;
	    // I only need a ring buffer of size "window".
            MEFiter iter = conts->next();

            while ( iter.hasNext() ) {
                cout << "AFP: in an iter" << endl;
		vector<int> data = iter.next();
		cout << "Got the data from the iter object." << endl;
		cout << "Amount of data read: " << data.size() << endl;

		// KFR filtering
		kfr::univector<double> uv_signal = kfr::make_univector( data );
		kfr::filtfilt( uv_signal, params_lo );	
		kfr::filtfilt( uv_signal, params_hi );	

		// How do I get timeStart? From the "Table of Contents" and block numbers?
		// Could ToC be put into "csv"?
		cout << "circbuf try to reset time" << endl;
	    	analysisFindPeaks::circbuf->reset( iter.timeStart(), iter.timeStep() );
		rawbuf->reset( iter.timeStart(), iter.timeStep() );
		cout << "circbuf time reset" << endl;

		// Filter: need to convert data[type int] to signal[type double].
		//auto zeroPhaseFiltered_tmp = filtfilt1.ZeroPhaseFiltering(signal);
		//auto zeroPhaseFiltered = filtfilt2.ZeroPhaseFiltering(zeroPhaseFiltered_tmp);
		cout << "Signal filtered." << endl;
		cout << "signal size: " << uv_signal.size() << endl;

                for ( int i=0; i<uv_signal.size(); i++ ) {
                //for ( int i=0; i<zeroPhaseFiltered.size(); i++ ) {
//                    cout << "i: " << i << "\t" << uv_signal[i] << endl;
                    analysisFindPeaks::circbuf->push( uv_signal[i] );
		    rawbuf->push( data[i] );
//                    cout << "pushed back" << endl;
	            if ( analysisFindPeaks::circbuf->isPeak() ) {
                        cout << i << " is a peak" << endl;
			vector<double> values = analysisFindPeaks::circbuf->getBuffer();
//			cout << "Got values." << endl;
			vector<double> raw_values = rawbuf->getBuffer();
//                        cout << "Got raw values." << endl;
			string valueString;
			for ( auto v: values ) {
//				cout << v << endl;
				snprintf( charArray, 12, "%.3f,", v );
				valueString.append( charArray );
			}
			string rawValueString;
			for ( auto v: raw_values ) {
//				cout << v << endl;
				snprintf( charArray, 12, "%.3f,", v );
				rawValueString.append( charArray );
			}
//                        cout << "resize" << endl;
			valueString.resize( valueString.size() - 1 );
			rawValueString.resize( rawValueString.size() - 1 );
//			cout << "valueString: " << valueString << endl;
//			cout << "rawValueString: " << rawValueString << endl;
			entry["data"] = valueString;
			entry["peakValue"] = to_string( analysisFindPeaks::circbuf->getMid() );
			entry["time"] = to_string(analysisFindPeaks::circbuf->getTime());
			entry["dbIDsource"] = eventsIDs["dbIDsource"]; 
			entry["dbIDcollection"] = eventsIDs["dbIDcollection"]; 
			entry["label"] = reqs["events_label"]; 
			// Comupte KB
			int KB = rawbuf->computeKB();
			cout << "KB: " << KB << endl;
			entry["KB"] = to_string(KB);
			insertThese.push_back( entry );
			// Set the unique constraints: dbIDsource and KB.
			constraint["KB"] = to_string(KB);
			constraint["dbIDsource"] = eventsIDs["dbIDsource"]; 
			constraint["dbIDcollection"] = eventsIDs["dbIDcollection"]; 
			constraints.push_back( constraint );	
                        // Check whether buffers should be written to MySQL
			if ( insertThese.size() > MySQLbufferLimit ) {
				cout << "Writing." << endl;
				dba->write( "events", insertThese, constraints );
				cout << "Wrote." << endl;
				peaks.clear();
			}
                    }
                }
	    }
        }
	if ( insertThese.size() > 0 ) {
		dba->write( "peaks", insertThese, constraints );
		peaks.clear();
	}
	cout << "Done." << endl;
}

void analysisFindPeaks::store( vector<long long> peakBuffer, vector<vector<int>> valuesBuffer ) {


}

void analysisFindPeaks::performance() {
        // Implementation of MyFunction

}

void analysisFindPeaks::graph() {
        // Implementation of MyFunction

}

void analysisFindPeaks::push_back( long long x ) {
    circbuf->push( x );
}

bool analysisFindPeaks::isPeak() {
    return analysisFindPeaks::circbuf->isPeak();
}

vector<double> analysisFindPeaks::getBuffer() {
    return analysisFindPeaks::circbuf->getBuffer();
}
