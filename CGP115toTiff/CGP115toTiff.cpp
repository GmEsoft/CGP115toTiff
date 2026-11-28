#include "HexDump.h"

#include <cctype>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include "CGP115.h"

const char title[] = "** CGP115toTiff - v0.0.1-alpha - (C) 2026 GmEsoft, All rights reserved. **";

const char help[] =
	"Usage:   CGP115toTiff [options] [-i:InputFile[.txt]] -o:OutputFile[.tif]\n"
	"         -i:Inputfile[.txt]   input source file (default: stdin)\n"
	"         -o:Outputfile[.tif]  output TIFF file\n"
	"Options: -D         Self-test/Demo page and exit\n"
	"         -Q         Draw test graphics patterns\n"
	"         -F:format  Paper format (A4, A3, Letter, Legal, Tabloid)\n"
	"         -T:n       Top Lines\n"
	"         -S         Skip lines at eject\n"
	"         -2         Print on 2 columns per page\n"
	"         -3         Print on 3 columns per page\n"
	"         -4         Print on 4 columns per page\n"
	"         -L         Lines per page [120]\n"
	"         -P         Size factor (1=normal, 2=double)\n"
	"         -Wn        Dot Weight (1-3)\n"
	"         -C         CR=CR (default: CR=CR+LF)\n"
	"         -U         CR=CR, LF=CR+LF (default: CR=CR+LF, LF=LF)\n"
	"         -Sn        Skip n lines at end of page\n";


using namespace std;


struct PaperFormat
{
	const char *name;
	const int width;
	const int height;
	const int unit;
};

PaperFormat paperFormats[] = {
	// Paper formats: name, width, height, unit
	{ "A4", 2102, 2973, 120 },
	{ "A3", 4204, 2973, 120 },
	{ "Letter", 2159, 2794, 120 },
	{ "Legal", 2159, 3556, 120 },
	{ "Tabloid", 4318, 3556, 120 },
};

bool equalsIgnoreCase( const string &left, const char *right )
{
	if ( left.size() != strlen( right ) )
		return false;

	for ( size_t i = 0; i < left.size(); ++i )
	{
		if ( tolower( static_cast<unsigned char>( left[i] ) ) !=
			 tolower( static_cast<unsigned char>( right[i] ) ) )
			return false;
	}
	return true;
}


int main( int argc, const char *argp[] )
{
	cerr << title << endl
		 << endl;

	char buf[256];
	const string stab = "\t";

	string infile, outfile, lstfile;
	bool squares = false;
	int columnCount = 1;

	bool test = false;

	int width = paperFormats[0].width;	 // page width in units
	int height = paperFormats[0].height; // page height in units
	int unit = paperFormats[0].unit;	 // unit size (1.2cm)

	int lines = 120;
	int toplines = 0;
	int skiplines = 0;
	int size = 2;
	int weight = 2;
	bool cr_crlf = true;
	bool lf_crlf = false;

	for ( int i = 1; i < argc; ++i )
	{
		const char *p = argp[i];
		char c = *argp[i];
		if ( c == '-' || c == '/' )
		{
			++p;
			c = *p++;
			switch ( toupper( c ) )
			{
			case '2':
				columnCount = 2;
				break;
			case '3':
				columnCount = 3;
				break;
			case '4':
				columnCount = 4;
				break;
			case 'I':
				if ( *p == ':' )
					++p;
				infile = p;
				break;
			case 'O':
				if ( *p == ':' )
					++p;
				outfile = p;
				break;
			case 'D':
				test = true;
				break;
			case 'F': {
				if ( *p == ':' )
					++p;
				string fmt = p;
				for ( const auto &pf : paperFormats )
				{
					if ( equalsIgnoreCase( fmt, pf.name ) )
					{
						width = pf.width;
						height = pf.height;
						unit = pf.unit;
						break;
					}
				}
			}
			break;
			case 'T':
				if ( *p == ':' )
					++p;
				toplines = atoi( p );
				break;
			case 'L':
				if ( *p == ':' )
					++p;
				lines = atoi( p );
				break;
			case 'P':
				if ( *p == ':' )
					++p;
				c = toupper( *p );
				size = atoi( p );
				break;
			case 'S':
				if ( *p == ':' )
					++p;
				skiplines = atoi( p );
				break;
			case 'W':
				if ( *p == ':' )
					++p;
				weight = atoi( p );
				break;
			case 'C':
				cr_crlf = false;
				break;
			case 'U':
				cr_crlf = false;
				lf_crlf = true;
				break;
			case 'Q':
				squares = true;
				break;
			case '?':
				cerr << help << endl;
				exit( 0 );
				break;
			}
		}
	}

	if ( !infile.empty() && infile.find( "." ) == string::npos )
	{
		infile += ".txt";
	}

	if ( !outfile.empty() && outfile.find( "." ) == string::npos )
	{
		outfile += ".tif";
	}


	ifstream in;

	if ( !infile.empty() )
	{
		in.open( infile.data(), ios::binary );

		if ( !in )
		{
			cerr << "Failed to open input file [" << infile << "]" << endl;
			exit( 1 );
		}
	}

	ofstream out;

	out.open( outfile.data(), ios::binary );

	if ( !out )
	{
		cerr << "Failed to open output file [" << outfile << "]" << endl;
		exit( 1 );
	}

	istream &istr = !infile.empty() ? in : cin;

	CGP115 prn( out, width, height, unit, 80, lines, false, columnCount );

	prn.setSize( size );
	prn.setCrLf( cr_crlf, lf_crlf );
	prn.setTopLines( toplines );
	prn.setSkipLines( skiplines );
	prn.setWeight( weight );

	if ( test || squares )
	{
		// Print test graphics patterns
		prn.gprint( "\x12" ); // enter graphics mode
		for ( int k = 0; k < 4; ++k )
		{
			prn.gprint( "J24,0,0,-24,-24,0,0,24\r" );
			prn.gprint( "R36,0\r" );
			prn.gputc( 'C' );
			prn.gputc( '0' + ( k + 1 ) % 4 );
			prn.gprint( "\r" ); // carriage return after 'C'
		}
		prn.gprint( "M0,-96\r" ); // move to position (0, -200)
		prn.gprint( "A\r" );	   // Return to text mode (Reset)
	}

	if ( test )
	{

		// Print ASCII characters from 32 to 127 in 4 colors
		for ( int i = 32; i < 128; ++i )
		{
			if ( i == 48 || i == 64 || i == 96 )
				prn.rotatePens();
			prn.gputc( char( i ) );
		}
		prn.gprint( "\r\r" );
		prn.rotatePens();

		// Print the title with small font
		prn.gprint( "\x12S0\rA\r" );
		prn.gprint( title );
		prn.gprint( "\x12S1\rA\r" );

		// Print the character set in hexadecimal format
		prn.gprint( "\r\r" );
		const char *hexhdr = "    0 1 2 3 4 5 6 7 8 9 A B C D E F ";
		prn.gprint( "Character Set\r" );
		prn.gprint( hexhdr );
		prn.gprint( "\r" );

		string hexchrs( "0123456789ABCDEF" );
		for ( int i = 2; i < 16; ++i )
		{
			for ( int j = 0; j < 1; ++j )
			{
				prn.gputc( hexchrs[i] );
				prn.gprint( " : " );
				for ( int k = 0; k < 16; ++k )
				{
					prn.gputc( char( 16 * i + k ) );
					prn.gputc( ' ' );
				}
				prn.gprint( j ? "\r" : "    " );
			}
		}
	}
	else
	{
		prn.gprint( "\n" ); // Start with a new line before printing the input stream
		while ( true )
		{
			int c = istr.get();
			if ( istr.eof() )
				break;
			prn.gputc( c );
		}
	}

	prn.eject();

	cerr << "Printed page(s): " << dec << prn.pages << endl;

	return prn.pages ? 0 : 9;
}
