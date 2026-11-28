#pragma once

#include <iostream>

#include "TypeDefs.h"

using namespace std;

// Writer class for writing binary data to an output stream with alignment and position tracking
class Writer
{
public:
	// Constructor for the Writer class, initializes the output stream and position
	Writer( ostream &ostr )
	: ostr_( ostr ), pos_( 0 )
	{
	}

	// Align the current position to the next even boundary (word alignment)
	void align()
	{
		if ( pos_ & 1 )
		{
			ostr_ << '\x00';
			++pos_;
		}
	}

	// Write a single byte to the output stream
	void writebyte( byte b )
	{
		ostr_ << b;
		++pos_;
	}

	// Write a 2-byte word to the output stream (little-endian)
	void writeword( word w )
	{
		align();
		writebyte( w & 0xFF );
		writebyte( w >> 8 );
	}

	// Write a 4-byte double word to the output stream (little-endian)
	void writedword( dword dw )
	{
		writeword( dw & 0xFFFF );
		writeword( dw >> 16);
	}

	// Write a directory entry (tag, type, count, value) to the output stream
	void writedirent( word tag, word type, dword count, dword value )
	{
		writeword( tag );
		writeword( type );
		writedword( count );
		writedword( value );
	}

	// Fill the output stream with zeros up to the specified position
	void fill( int pos )
	{
		while ( pos_ < pos )
			writebyte( 0 );
	}

	// Write a null-terminated string to the output stream
	void writestr( const char *str )
	{
		align();
		for (;;)
		{
			char c = *str++;
			writebyte( c );
			if ( !c )
				break;
		}
	}

	// Get the current position in the output stream
	size_t pos()
	{
		return pos_;
	}

	// Seek to the specified position in the output stream
	void seek( size_t pos )
	{
		ostr_.seekp( pos );
		pos_ = pos;
	}

private:
	ostream &ostr_; // Output stream for writing binary data
	size_t pos_;	// Current position in the output stream
};
