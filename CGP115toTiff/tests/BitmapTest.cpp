#include "../CGP115.h"

#include <cassert>
#include <fstream>
#include <sstream>
#include <string>

void checkPen( CGP115 &plotter, Bitmap::Color color )
{
	plotter.bitmap.clear();
	plotter.gputc( '!' );
	bool drawn = false;
	for ( size_t i = 0; i < plotter.bitmap.size; ++i )
	{
		byte pixel[] = { byte( plotter.bitmap.bitmap[i] >> 4 ), byte( plotter.bitmap.bitmap[i] & 0x0F ) };
		for ( int j = 0; j < 2; ++j )
			if ( pixel[j] )
			{
				assert( pixel[j] == color );
				drawn = true;
			}
	}
	assert( drawn );
}

int main( int argc, char **argv )
{
	assert( argc == 2 );
	{
		std::ostringstream output;
		CGP115 plotter( output, 1940, 3552, 240, 80, 72 );
		checkPen( plotter, Bitmap::Black );
		const Bitmap::Color pens[] = { Bitmap::Black, Bitmap::Blue, Bitmap::Green, Bitmap::Red };
		for ( int i = 1; i <= 4; ++i )
		{
			plotter.rotatePens();
			checkPen( plotter, pens[i % 4] );
		}
		for ( int i = 0; i < 4; ++i )
		{
			plotter.setColor( i );
			plotter.rotatePens();
			checkPen( plotter, pens[( i + 1 ) % 4] );
			plotter.setColor( i );
			checkPen( plotter, pens[i] );
		}
		std::ostringstream errors;
		std::streambuf *oldErrors = std::cerr.rdbuf( errors.rdbuf() );
		plotter.setColor( -1 );
		plotter.setColor( 4 );
		std::cerr.rdbuf( oldErrors );
		assert( errors.str().find( "-1" ) != std::string::npos );
		assert( errors.str().find( "4" ) != std::string::npos );
		checkPen( plotter, Bitmap::Red );
		plotter.rotatePens();
		checkPen( plotter, Bitmap::Black );
	}

	Bitmap bmp( 9, 2, 480, 12, 12, 10, 10 );
	assert( bmp.width == 9 && bmp.height == 2 );
	assert( bmp.rowbytes == 5 && bmp.size == 10 );
	for ( size_t i = 0; i < bmp.size; ++i )
		assert( bmp.bitmap[i] == 0 );

	bmp.set( 0, 0 );
	assert( bmp.bitmap[0] == 0x70 );
	bmp.clear();

	const Bitmap::Color colors[] = {
		Bitmap::White, Bitmap::Cyan, Bitmap::Magenta, Bitmap::Blue,
		Bitmap::Yellow, Bitmap::Green, Bitmap::Red, Bitmap::Black
	};
	for ( int i = 0; i < 8; ++i )
	{
		for ( int j = 0; j < 8; ++j )
		{
			bmp.clear();
			bmp.setColor( colors[i] );
			bmp.set( 0, 0 );
			bmp.setColor( colors[j] );
			bmp.set( 0, 0 );
			assert( bmp.bitmap[0] == ( ( i | j ) << 4 ) );
		}
	}
	bmp.clear();
	for ( int i = 0; i < 8; ++i )
	{
		bmp.setColor( colors[i] );
		bmp.set( i, 0 );
	}
	bmp.setColor( Bitmap::Cyan );
	bmp.set( 8, 0 );
	bmp.setColor( Bitmap::Yellow );
	bmp.set( 8, 0 );
	bmp.setColor( Bitmap::Magenta );
	bmp.set( 0, 1, 2, 1 );
	bmp.setColor( Bitmap::Cyan );
	bmp.set( 1, 1 );
	bmp.set( -1, 0 );
	bmp.set( 9, 0 );
	bmp.set( 0, 2 );
	assert( bmp.bitmap[4] == 0x50 && bmp.bitmap[5] == 0x23 );
	assert( bmp.bitmap[9] == 0 );

	std::string prefix( argv[1] );
	std::ofstream out( ( prefix + "-multi.tif" ).c_str(), std::ios::binary );
	assert( out );
	TiffWriter tiff( bmp, out );
	tiff.print();
	bmp.clear();
	bmp.set( 8, 1 ); // clear preserves the current cyan pen
	assert( bmp.bitmap[9] == 0x10 );
	tiff.print();
	out.close();
	assert( out );

	Bitmap single( 9, 1, 480, 12, 12, 10, 10 );
	single.setColor( Bitmap::Red );
	single.set( 8, 0 );
	std::ofstream one( ( prefix + "-single.tif" ).c_str(), std::ios::binary );
	assert( one );
	TiffWriter oneTiff( single, one );
	oneTiff.print();
	one.close();
	assert( one );
}
