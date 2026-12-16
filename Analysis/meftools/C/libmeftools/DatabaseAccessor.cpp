// iatabaseAccessor.cpp
// Mark R. Bower
// Yale University
/*
  #'  Organizes MySQL database activity. 
  #'    For general use, create a Singleton that allows users to set their defaults.
  #' 
*/
#include <iostream>
#include <mysql/mysql.h>
#include <mysqlx/xdevapi.h>
#include <string>
#include <map>


#include "PreparedStatementBuilder.h"
#include "DatabaseAccessor.h"

using namespace std;
using namespace psb;

mysqlx::SqlResult DatabaseAccessor::createTable( string tableName, string tableValues ) {

}

// runQuery checks for a valid result
MYSQL_RES* DatabaseAccessor::runQuery( string queryString ) {
	if (mysql_query(conn, queryString.c_str())) {
	    fprintf(stderr, "Query failed: %s\n", mysql_error(conn));
	    return NULL;
	}
	result = mysql_store_result(conn);
	if (result == NULL) {
	    fprintf(stderr, "Could not retrieve result set: %s\n", mysql_error(conn));
	    return NULL;
	}
	return( result );
}

// runSQL does not return a result
bool DatabaseAccessor::runSQL( string queryString ) {
	if (mysql_query(conn, queryString.c_str())) {
	    fprintf(stderr, "Query failed: %s\n", mysql_error(conn));
	    return 0;
	}
	return 1;
}

bool DatabaseAccessor::mapInsert( string tableName, map<string,string> fixed_values, map<long long,map<string,string>> variables ) {
	// Prepare the statement
	MYSQL_STMT *stmt;
//	MYSQL_BIND bind[5];
	MYSQL_BIND bind[2];
	char *value0 = "subject";
	unsigned long length0 = strlen(value0);
	char *value1 = "example";
	unsigned long length1 = strlen(value1);
	long long value2 = 42;
	unsigned long length3;
	int status;
	char varcharValue[100];
	unsigned long varcharLength;

	cout << "Running" << endl;
	stmt = mysql_stmt_init(conn);
	if ( !stmt ) {
		cout << "Could not initialize statement." << endl;
	}
        cout << "Statement initialized" << endl;

//	string query = "INSERT INTO peaks (subject,session,time,peakValue,waveform) VALUES (?,?,?,?,?);";
	string query = "INSERT INTO peaks (peakValue,subject) VALUES (?,?);";
	int stmt_lengthi = query.length();
	unsigned long stmt_length = (unsigned long)stmt_lengthi;
	cout << query << endl;
	status = mysql_stmt_prepare(stmt, query.c_str(), stmt_length );
  	if (status) {
	    cout << "Failed on prepare" << endl;
	    cout << query << endl;
	    fprintf(stderr, "Error: %s (errno: %d)\n", mysql_stmt_error(stmt), mysql_stmt_errno(stmt));
	    exit(1);
	} else {
		cout << "Statement looks good." << endl;
	}
	memset(bind, 0, sizeof(bind));

	// Start a transaction
	int fixedLength = fixed_values.size();
	
	cout << "FIXED VALUES" << endl;
	int count = 0;
	for ( auto element: fixed_values ) {
		cout << count << "\t" << element.first << "\t" << element.second << endl;
		bind[1].buffer_type = MYSQL_TYPE_STRING;
		string value = element.second;
		bind[1].buffer = (char *)value.c_str();
		bind[1].buffer_length = value.length();
		bind[1].is_null = 0;
		count++;
	}

	cout << "VARIABLES" << endl;
	runSQL( "START TRANSACTION;" );
	try {
		for ( auto const &[outer_key, inner_map] : variables ) {
			for ( auto const &[inner_key, inner_value] : inner_map ) {
                                if ( inner_key == "peakValue" ) {
					cout << count << "\t" << inner_key << "\t" << inner_value << endl;
                                        bind[0].buffer_type = MYSQL_TYPE_DOUBLE;
                                        double dvalue = std::stod( inner_value );
                                        bind[0].buffer = (char*)&dvalue;
                                        bind[0].length = 0;
                                        bind[0].is_null = 0;
				} else {
					bind[2].buffer_type = MYSQL_TYPE_LONGLONG;
					bind[2].buffer = (long long*)&outer_key;
					bind[2].length = 0;
					bind[2].is_null = 0;
		
					bind[4].buffer_type = MYSQL_TYPE_VARCHAR;
					bind[4].buffer = (char *)inner_value.c_str();
					length3 = strlen( inner_value.c_str() );
					bind[4].length = &length3;
					bind[4].is_null = 0;
					cout << count << ":\t" << outer_key << "\t" << inner_value << endl;
				}
			}
			cout << "binding" << endl;
			status = mysql_stmt_bind_param(stmt, bind);
			if (status) {
			    fprintf(stderr, "Error: %s (errno: %d)\n", mysql_stmt_error(stmt), mysql_stmt_errno(stmt));
			    exit(1);
			} else {
			    cout << "Binding looks good." << endl;
			}

			cout << "executing statement" << endl;
			status = mysql_stmt_execute(stmt);
			if (status) {
			    fprintf(stderr, "Error: %s (errno: %d)\n",
			            mysql_stmt_error(stmt), mysql_stmt_errno(stmt));
			    exit(1);
			}
			cout << "executed statement" << endl;
		}
		// Commit the transaction if everything went well
		cout << "committing" << endl;
		runSQL( "COMMIT;" );
	} catch (const mysqlx::Error &err) {
		// Rollback the transaction in case of an error
		runSQL( "ROLLBACK;" );
		cout << "rolled back" << endl;
	} 
	cout << "closing statement" << endl;
	if (mysql_stmt_close(stmt)) {
	  fprintf(stderr, " failed while closing the statement\n");
	  fprintf(stderr, " %s\n", mysql_error(conn));
	  exit(0);
	}
	cout << "exiting function" << endl;
}

bool DatabaseAccessor::write( string tableName, map<string,string> insertThis ) {
        void** uniquePtr = new void*[ insertThis.size() ];

        if ( !builder.getInitialized() ) {
                cout << "DatabaseAccessor initializes the PreparedStatementBuilder." << endl;
                map<string,string> typeMap = getColumnTypes( tableName );
                builder = PreparedStatementBuilder( conn, tableName, insertThis, typeMap );
        }

        int count=0;
        // Iterate through the list
        cout << "Starting iteration." << endl;
        builder.clear();
        for ( const auto& [key,value] : insertThis ) {
                void* tmp = static_cast<void*>(uniquePtr[count]);
		cout << count << "\t" << key << "\t" << value << "\t" << tmp << endl;
                builder.addEntry( key, value, tmp );
		count++;
        }
        persist( builder );
	delete[] uniquePtr;

        return 1;
}

bool DatabaseAccessor::write( string tableName, list<map<string,string>> insertThese ) {
//	vector<void*> uniquePtr;
//	uniquePtr.reserve( insertThese.front().size() );

//	if ( !builder.getInitialized() ) {
//	        cout << "DatabaseAccessor initializes the PreparedStatementBuilder." << endl;
//		map<string,string> typeMap = getColumnTypes( tableName );
//		builder = PreparedStatementBuilder( conn, tableName, insertThese, typeMap );
//	}

//	int count=0;
	list<map<string,string>>::iterator it = insertThese.begin();
        // Iterate through the list
	cout << "Starting iteration." << endl;
        while (it != insertThese.end()) {
		write( tableName, *it );
//		builder.clear();
//		for ( const auto& [key,value] : *it ) {
//			void* tmp = static_cast<void*>(uniquePtr[count]);
//			builder.addEntry( key, value, tmp );
//		}
//		persist( builder );
		it++;
	}
	return 1;
}

bool DatabaseAccessor::write( string tableName, map<string,string> insertThese, map<string,string> uniqueValues ) {
	int totalValues = insertThese.size() + uniqueValues.size();
        void** uniquePtr = new void*[ totalValues ];

	if ( !builder.getInitialized() ) {
	        cout << "DatabaseAccessor initializes the PreparedStatementBuilder." << endl;
		map<string,string> typeMap = getColumnTypes( tableName );
		builder = PreparedStatementBuilder( conn, tableName, insertThese, typeMap, uniqueValues );
	}

	int count=0;
//	list<map<string,string>>::iterator it = insertThese.begin();
//	list<map<string,string>>::iterator itu = uniqueValues.begin();
        // Iterate through the list
	cout << "Starting iteration." << endl;
//        while (it != insertThese.end()) {
		builder.clear();
		for ( const auto& [key,value] : insertThese ) {
			void* tmp = static_cast<void*>(uniquePtr[count]);
			builder.addEntry( key, value, tmp );
		}
		for ( const auto& [key,value] : uniqueValues ) {
			void* tmp = static_cast<void*>(uniquePtr[count]);
			builder.addUnique( key, value, tmp );
		}
		persist( builder );
//		it++;
//	}
	return 1;
}

bool DatabaseAccessor::write( string tableName, list<map<string,string>> insertThese, list<map<string,string>> uniqueValues ) {
	list<map<string,string>>::iterator it = insertThese.begin();
	list<map<string,string>>::iterator itu = uniqueValues.begin();

        // Iterate through the list
	cout << "Starting iteration." << endl;
        while (it != insertThese.end()) {
		write( tableName, *it, *itu );
		it++;
		itu++;
	}
	return 1;
}

string DatabaseAccessor::readID( string queryStr ) {
	// A special purpose read query for UUID values.
	string dbID;
        MYSQL_RES* result = runQuery( queryStr );
        if ( result == NULL ) {
                cout << "Failure on \'DatabaseAccessor reading a UUID\'." << endl;
                return 0;
        }
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result)) != NULL) {
            for (int i = 0; i < mysql_num_fields(result); i++) {
//                std::cout << row[i] << " ";
                dbID = row[i];
            }
            std::cout << std::endl;
        }
        mysql_free_result(result);
	if ( dbID.empty() ) {
                cout << "Failure on \'DatabaseAccessor reading a UUID. Nothing found.\'." << endl;
                return 0;
        }
	return dbID;
}

map<string,string> DatabaseAccessor::getColumnTypes( string tableName ) {
	map<string,string> typeMap; // Make the typeMap here to return for the PSB constructor.
        char queryStr[128];
        sprintf( queryStr,"SHOW FIELDS FROM %s;", tableName.c_str() );
	cout << "Query: " << queryStr << endl;
        MYSQL_RES* result = runQuery( queryStr );
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result)) != NULL) {
		string name = row[ 0 ];
		string tmp = row[ 1 ];
		string type = tmp.substr( 0, tmp.find("\(") );
		typeMap[ name ] = type;
		cout << "TYPE:: " << name << "\t" << type << endl;
        }
	cout << "Done with getColumnTypes" << endl;
	return typeMap;
}

void DatabaseAccessor::persist( PreparedStatementBuilder builder ) {
	cout << "Starting persist." << endl;
	stmt = builder.generateStatement();

        runSQL( "START TRANSACTION;" );
        try {
                cout << "executing statement" << endl;
                int status = mysql_stmt_execute(stmt);
                if (status) {
                        fprintf(stderr, "Error: %s (errno: %d)\n",
                                    mysql_stmt_error(stmt), mysql_stmt_errno(stmt));
                        exit(1);
                }
                cout << "executed statement" << endl;
                runSQL( "COMMIT;" );
        } catch (const mysqlx::Error &err) {
                // Rollback the transaction in case of an error
                runSQL( "ROLLBACK;" );
                cout << "rolled back" << endl;
        }

}

string DatabaseAccessor::getPreviousID( string tableName ) {
	string queryStr = "SELECT bin_to_uuid(uuid) AS uuid FROM " + tableName + " ORDER BY created_at DESC LIMIT 1";
	cout << queryStr << endl;

        MYSQL_RES* result = runQuery( queryStr );
        if ( result == NULL ) {
                cout << "Failure on \'DatabaseAccessor reading a UUID\'." << endl;
                return 0;
        }   
	string dbID;
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(result)) != NULL) {
	    cout << "Got a row." << endl;
            for (int i = 0; i < mysql_num_fields(result); i++) {
                dbID = row[i];
		cout << "dbID: " << dbID << endl;
            }
        }
        mysql_free_result(result);
	return( dbID );
}

void DatabaseAccessor::reset() {
	builder.clear();
}



