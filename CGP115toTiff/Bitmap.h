#pragma once

#include <cstring>

#include "TypeDefs.h"

class Bitmap
{
public:
	// Each bit represents an absorbing ink component; overlapping colors combine.
	enum Color
	{
		White = 0,
		Cyan = 1,
		Magenta = 2,
		Blue = Cyan | Magenta,
		Yellow = 4,
		Green = Cyan | Yellow,
		Red = Magenta | Yellow,
		Black = Cyan | Magenta | Yellow
	};

	int ppdh;		 // pixels per horizontal dot
	int dpch;		 // dots per character horizontally
	int dpih;		 // dots per inch horizontally
	int ppih;		 // pixels per inch horizontally
	int width;		 // bitmap width in pixels
	int ppdv;		 // pixels per vertical dot
	int dpcv;		 // dots per character vertically
	int dpiv;		 // dots per inch vertically
	int ppiv;		 // pixels per inch vertically
	int height;		 // bitmap height in pixels

	size_t rowbytes; // number of bytes per row
	byte *bitmap;	 // pointer to bitmap data
	size_t size;	 // size of the bitmap in bytes

	Bitmap(
		int p_width,  // width of the bitmap in units
		int p_height, // height of the bitmap in units
		int p_unit,	  // unit size (e.g., 254 for 1/254 inch)
		int p_dpch,	  // dots per character horizontally
		int p_dpcv,	  // dots per character vertically
		int p_cpih,	  // characters per inch horizontally
		int p_cpiv	  // characters per inch vertically
	)
	{
		// "dot" = printer dot  => dpi = printer dot per inch
		// "pix" = bitmap pixel => ppi = bitmap pixel per inch

		// for A4 paper size
		ppdh = 4;						 // 4 pixels per dot horizontally
		dpch = p_dpch;					 // 12 dots per char
		dpih = dpch * p_cpih;			 // 12 * 10 = 120 dots per inch
		ppih = ppdh * dpih;				 // 6 * 120 = 720 pixels per inch
		width = ppih * p_width / p_unit; // 720 * 2100 / 254 = 5952 pixels wide

		ppdv = 4;						   // 4 pixels per dot vertically
		dpcv = p_dpcv;					   // 12 dots per char
		dpiv = dpcv * p_cpiv;			   // 12 * 6 = 72 dots per inch
		ppiv = ppdv * dpiv;				   // 2 * 72 = 144 pixels per inch
		height = ppiv * p_height / p_unit; // 144 * 3100 / 254 = 1757 pixels high

		rowbytes = ( size_t( width ) + 1 ) / 2;
		size = size_t( height ) * rowbytes;
		bitmap = new byte[size];
		color = Black;
		clear();
	}

	~Bitmap()
	{
		delete[] bitmap;
	}

	// The initial pen is black. Clearing the paper does not change the pen.
	void setColor( Color p_color )
	{
		color = p_color;
	}

	// Set the current pen color for drawing
	void set( int x, int y )
	{
		if ( x >= 0 && x < width && y >= 0 && y < height )
		{
			size_t pos = size_t( y ) * rowbytes + size_t( x ) / 2;
			bitmap[pos] |= byte( color << ( ( x & 1 ) ? 0 : 4 ) );
		}
	}

	// Set a rectangular area of the bitmap to the current pen color
	void set( int x, int y, int xsize, int ysize )
	{
		for ( int i=x; i<x+xsize; ++i )
			for ( int j=y; j<y+ysize; ++j )
				set( i, j );
	}

	// Clear the bitmap to all zeros
	void clear()
	{
		memset( bitmap, 0, size );
	}

private:
	Color color; // current pen color for drawing
};
