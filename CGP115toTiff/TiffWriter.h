#pragma once

#include "Bitmap.h"
#include "Writer.h"
#include "PackBits.h"
#include "DateTime.h"

#include <vector>

class TiffWriter
{
public:
	Bitmap &bmp;
	Writer w;

	// TIFF writer for the given bitmap and output stream
	// p_bitmap: reference to the bitmap to be written
	// p_ostr: output stream for the TIFF data
	TiffWriter( Bitmap &p_bitmap, ostream &p_ostr )
		: bmp( p_bitmap ), w( p_ostr ), nextifd( 0 )
	{
		init();
	}

	// Initialize the TIFF writer
	// Writes the TIFF header and prepares for writing IFDs
	void init()
	{
		w.writeword( 0x4949 ); // 'II' Intel byte order
		w.writeword( 42 );	   // Magic number

		nextifd = w.pos();
		w.writedword( 0 );
	}

	// Write the TIFF file to the output stream
	// This includes writing the IFDs, strip offsets, strip byte counts, and image data
	void print()
	{
		// Prepare the TIFF file for writing by initializing the IFD and calculating offsets for strips and other data
		writeifd();

		// IFD
		int offset = w.pos();

		// Calculate the initial offset for the first strip and other data sections
		int ndirents = 15;
		offset += 2 + 12 * ndirents + 4 + 12 /*filler*/;

		// Image dimensions (width and height in pixels)
		int imagewidth = bmp.width;
		int imageheight = bmp.height;

		// 1 = no compression; 0x8005 = packbits
		// int compression = 1;
		int compression = 0x8005;

		// Pack each row separately for Microsoft Office Document Imaging
		// (TIFF6.pdf Section 9: PackBits Compression, p.42 (!))
		int rowsperstrip = compression != 1 ? 1 : 16;

		// Calculate the number of strips needed for the image
		int nstrips = ( imageheight + rowsperstrip - 1 ) / rowsperstrip;

		// Calculate the total number of bytes for each strip
		int stripoffsets = offset;
		// Reserve space for the strip offsets
		offset += nstrips * 4;

		// Calculate the total number of bytes for all strips
		int stripbytecount = bmp.rowbytes * rowsperstrip;

		// Reserve space for the strip byte counts
		int stripbytecounts = offset;
		offset += nstrips * 4;

		// Calculate the offset for the xresolution field
		int xresolution = offset;
		offset += 8;

		// Calculate the offset for the yresolution field
		int yresolution = offset;
		offset += 8;

		// Calculate the offset for the color map
		int colormap = offset;
		offset += 3 * 16 * 2;

		// Software and datetime information for the TIFF file
		const char *psoftware = "CGP115toTiff";
		int software = offset;
		offset += align( strlen( psoftware ) + 1 );

		string pdatetime = DateTime().tiffDateTime(); //"2024:08:25 13:58:59";
		int datetime = offset;
		offset += align( pdatetime.size() + 1 );

		// Calculate the offset for the next IFD and the strip data sections
		int next = offset;
		vector<string> strips( nstrips );
		for ( int i = 0; i < nstrips; ++i )
		{
			strips[i] = getstrip( i, stripbytecount, compression );
			next += align( strips[i].size() );
		}

		w.writeword( ndirents );						 // # of dir entries
		w.writedirent( 0x00FE, 0x0004, 1, 0 );			 // new subfile type
		w.writedirent( 0x0100, 0x0004, 1, imagewidth );	 // image width
		w.writedirent( 0x0101, 0x0004, 1, imageheight ); // image length
		w.writedirent( 0x0102, 0x0003, 1, 4 );			 // bits per sample
		w.writedirent( 0x0103, 0x0004, 1, compression ); // compression
		w.writedirent( 0x0106, 0x0003, 1, 3 );			 // palette color
		w.writedirent( 0x0111, 0x0004, nstrips, nstrips == 1 ? offset : stripoffsets );
		w.writedirent( 0x0116, 0x0004, 1, rowsperstrip ); // rowsperstrip
		w.writedirent( 0x0117, 0x0004, nstrips, nstrips == 1 ? strips[0].size() : stripbytecounts );
		w.writedirent( 0x011A, 0x0005, 1, xresolution );					// xresolution
		w.writedirent( 0x011B, 0x0005, 1, yresolution );					// yresolution
		w.writedirent( 0x0128, 0x0003, 1, 3 );								// resolution unit (2=inches, 3=centimeters)
		w.writedirent( 0x0131, 0x0002, strlen( psoftware ) + 1, software ); // software
		w.writedirent( 0x0132, 0x0002, pdatetime.size() + 1, datetime );	// datetime
		w.writedirent( 0x0140, 0x0003, 3 * 16, colormap );					// RGB color map
		nextifd = w.pos();
		w.writedword( 0 ); // next dirent pointer (0 indicates no more IFDs)
		// Write the next IFD pointer (0 indicates no more IFDs)
		// Fill the reserved space for the strip offsets
		w.fill( stripoffsets );

		// Write the strip offsets
		for ( int i = 0; i < nstrips; ++i )
		{
			w.writedword( offset );
			offset += align( strips[i].size() );
		}

		// Write the strip byte counts
		for ( int i = 0; i < nstrips; ++i )
		{
			w.writedword( strips[i].size() );
		}

		// Write the xresolution (horizontal resolution in pixels per inch)
		w.writedword( bmp.ppih * 5); // numerator of xresolution
		w.writedword( 6 );		  // denominator of xresolution

		// Write the yresolution (vertical resolution in pixels per inch)
		w.writedword( bmp.ppiv * 5 ); // numerator of yresolution
		w.writedword( 6 );		  // denominator of yresolution

		// Write the RGB color map (TIFF stores the red, green and blue palette components in separate arrays)
		for ( int component = 0; component < 3; ++component )
			for ( int color = 0; color < 16; ++color )
			{
				word value = color & ( 1 << component ) ? 0 : 0xFFFF;
				if ( component == 1 && ( color & 7 ) == Bitmap::Green )
					value = 0x8080;
				w.writeword( value );
			}

		// Write the software field
		w.writestr( psoftware );

		// Write the datetime field
		w.writestr( pdatetime.data() );

		// Write the strip data
		for ( int i = 0; i < nstrips; ++i )
		{
			w.align();
			for ( int j = 0; j < strips[i].size(); ++j )
			{
				w.writebyte( strips[i][j] );
			}
		}
	}


private:
	// Returns the data for the specified strip, applying the given compression method
	// nstrip: index of the strip
	// stripbytecount: number of bytes in the strip
	// compression: compression method (1 = no compression, 0x8005 = PackBits)
	string getstrip( int nstrip, int stripbytecount, int compression )
	{
		string ret;

		int p = nstrip * stripbytecount;

		switch ( compression )
		{
		case 1: // no compression
		{
			for ( int i = 0; i < stripbytecount; ++i )
				ret += p < bmp.size ? bmp.bitmap[p++] : 0;
			break;
		}
		case 0x8005: {

			int len =
				( p + stripbytecount < bmp.size )
					? stripbytecount
					: bmp.size - p;

			string str( (const char *)( bmp.bitmap + p ), len );
			ret = PackBits().pack( (const byte *)str.data(), str.size(), 0, str.size() );
			break;
		}
		}
		return ret;
	}

	// Writes the next IFD (Image File Directory) pointer
	void writeifd()
	{
		size_t curpos = w.pos();
		w.seek( nextifd );
		w.writedword( curpos );
		w.seek( curpos );
	}

	// Aligns the given offset to the next even boundary (TIFF requires word alignment)
	int align( int offset )
	{
		return offset & 1 ? offset + 1 : offset;
	}

	// Next IFD pointer for the TIFF file (used to link multiple IFDs)
	size_t nextifd;
};
