#include "../CGP115.h"

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

struct ConstructorOutput
{
	explicit ConstructorOutput( std::ostream &output )
		: output_( output ), previous_( std::cerr.rdbuf( messages_.rdbuf() ) ) {}
	~ConstructorOutput()
	{
		std::cerr.rdbuf( previous_ );
		assert( messages_.str().find( "Initializing CGP115 with width=" ) == 0 );
	}
	operator std::ostream &() { return output_; }

	std::ostream &output_;
	std::ostringstream messages_;
	std::streambuf *previous_;
};

struct TestPlotter : CGP115
{
	explicit TestPlotter( std::ostream &output, bool twoColumns = false, int lines = 72 )
		: CGP115( ConstructorOutput( output ), twoColumns ? 4200 : 1940, 3552, 240, 80, lines, twoColumns ) {}
};

struct CGP115TestAccess
{
	static bool hasOrigin( const CGP115 &plotter ) { return plotter.hasGraphicsOrigin_; }
	static int originX( const CGP115 &plotter ) { return plotter.graphicsOriginX_; }
	static int originY( const CGP115 &plotter ) { return plotter.graphicsOriginY_; }
	static int penX( const CGP115 &plotter ) { return plotter.xpos; }
	static int penY( const CGP115 &plotter ) { return plotter.ypos; }
	static void setPen( CGP115 &plotter, int x, int y ) { plotter.xpos = x; plotter.ypos = y; }
	static int characterSize( const CGP115 &plotter ) { return plotter.size; }
	static int lineStyle( const CGP115 &plotter ) { return plotter.lineStyle_; }
	static int pixelX( const CGP115 &plotter, int x ) { return plotter.xmargin + x * plotter.xsizenum / plotter.xsizeden; }
	static int pixelY( const CGP115 &plotter, int y ) { return plotter.ymargin + y * plotter.ysizenum / plotter.ysizeden; }
	static bool graphics( const CGP115 &plotter ) { return plotter.graphics; }
	static int column( const CGP115 &plotter ) { return plotter.column_; }
	static int columnCount( const CGP115 &plotter ) { return plotter.columnCount_; }
	static int maxX( const CGP115 &plotter ) { return plotter.xposmax; }
};

byte pixel( const CGP115 &plotter, int x, int y )
{
	byte packed = plotter.bitmap.bitmap[ size_t( y ) * plotter.bitmap.rowbytes + size_t( x ) / 2 ];
	return byte( ( x & 1 ) ? packed & 0x0F : packed >> 4 );
}

void testTwoColumns()
{
	std::ostringstream output;
	TestPlotter plotter( output, true );
	plotter.setSize( 1 );
	assert( CGP115TestAccess::maxX( plotter ) == 480 );
	const int left = CGP115TestAccess::pixelX( plotter, 0 );
	assert( left == 120 );
	const int top = CGP115TestAccess::pixelY( plotter, 0 );
	plotter.gprint( "!" );
	std::vector<byte> first( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.gputc( 0x0C );
	assert( plotter.pages == 0 && CGP115TestAccess::column( plotter ) == 1 );
	const int right = CGP115TestAccess::pixelX( plotter, 0 );
	assert( right == 2160 );
	assert( right - ( left + 480 * 4 ) == 120 );
	assert( plotter.bitmap.width - ( right + 480 * 4 ) == 120 );
	plotter.gprint( "!" );
	bool drawn = false;
	for ( int y = top - 40; y < top + 40; ++y )
		for ( int x = 0; x < 40; ++x )
		{
			byte expected = byte( ( ( left + x ) & 1 )
				? first[size_t( y ) * plotter.bitmap.rowbytes + size_t( left + x ) / 2] & 0x0F
				: first[size_t( y ) * plotter.bitmap.rowbytes + size_t( left + x ) / 2] >> 4 );
			assert( pixel( plotter, right + x, y ) == expected );
			drawn = drawn || expected != Bitmap::White;
		}
	assert( drawn );
	plotter.gputc( 0x0C );
	assert( plotter.pages == 1 && CGP115TestAccess::column( plotter ) == 0 );
	plotter.gprint( "!" );
	plotter.eject();
	assert( plotter.pages == 2 );
	plotter.eject();
	assert( plotter.pages == 2 );

	std::ostringstream blankOutput;
	TestPlotter blank( blankOutput, true );
	blank.gputc( 0x0C );
	assert( CGP115TestAccess::column( blank ) == 1 && blank.pages == 0 );
	blank.gprint( "!" );
	blank.eject();
	assert( blank.pages == 1 );

	std::ostringstream overflowOutput;
	TestPlotter overflow( overflowOutput, true, 2 );
	overflow.setSize( 1 );
	for ( int i = 0; i < 79; ++i )
		overflow.gputc( '!' );
	assert( CGP115TestAccess::penX( overflow ) == 79 * 6 );
	assert( CGP115TestAccess::penY( overflow ) == 0 );
	overflow.gputc( '!' );
	assert( CGP115TestAccess::penX( overflow ) == 0 );
	assert( CGP115TestAccess::penY( overflow ) == 12 );
	for ( int i = 0; i < 80; ++i )
		overflow.gputc( '!' );
	assert( overflow.pages == 0 && CGP115TestAccess::column( overflow ) == 1 );
	for ( int i = 0; i < 160; ++i )
		overflow.gputc( '!' );
	assert( overflow.pages == 1 && CGP115TestAccess::column( overflow ) == 0 );
	overflow.eject();
	assert( overflow.pages == 1 );

	std::ostringstream marginOutput;
	TestPlotter margin( marginOutput, true, 4 );
	margin.setSize( 1 );
	margin.setTopLines( 1 );
	margin.setSkipLines( 2 );
	margin.gprint( "!\r\r" );
	assert( CGP115TestAccess::column( margin ) == 1 );
	assert( CGP115TestAccess::penY( margin ) == 12 );
	margin.gprint( "!\r\r" );
	assert( margin.pages == 1 && CGP115TestAccess::column( margin ) == 0 );
	assert( CGP115TestAccess::penY( margin ) == 12 );

	std::ostringstream graphicsOutput;
	TestPlotter graphics( graphicsOutput, true );
	graphics.gputc( 0x12 );
	graphics.gprint( "M0,-100D999,-100\r" );
	const int edge = CGP115TestAccess::pixelX( graphics, 480 );
	const int y = CGP115TestAccess::pixelY( graphics, 100 );
	assert( pixel( graphics, edge - 1, y ) == Bitmap::Black );
	assert( pixel( graphics, edge, y ) == Bitmap::White );
	graphics.gputc( 0x11 );
	graphics.gputc( 0x0C );
	graphics.gputc( 0x12 );
	graphics.gprint( "M0,-100D999,-100\r" );
	const int rightStart = CGP115TestAccess::pixelX( graphics, 0 );
	assert( pixel( graphics, edge, y ) == Bitmap::White );
	assert( pixel( graphics, rightStart, y ) == Bitmap::Black );
	assert( pixel( graphics, rightStart + 480 * 4, y ) == Bitmap::White );

	std::ostringstream textClipOutput;
	TestPlotter textClip( textClipOutput, true );
	textClip.setSize( 1 );
	CGP115TestAccess::setPen( textClip, 477, 100 );
	const int textEdge = CGP115TestAccess::pixelX( textClip, 480 );
	textClip.gputc( '!' );
	const int textY = CGP115TestAccess::pixelY( textClip, 100 );
	for ( int py = textY - 30; py < textY + 30; ++py )
		for ( int px = textEdge; px < textEdge + 30; ++px )
			assert( pixel( textClip, px, py ) == Bitmap::White );

	std::ostringstream narrowOutput;
	bool rejected = false;
	try
	{
		CGP115 narrow( ConstructorOutput( narrowOutput ), 1940, 3552, 240, 80, 72, true );
	}
	catch ( const std::invalid_argument & )
	{
		rejected = true;
	}
	assert( rejected );
}

void testGraphicsOrigin()
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gputc( '!' );
	plotter.gputc( 0x0A );
	const int initialY = CGP115TestAccess::penY( plotter );
	assert( initialY != 0 );
	assert( !CGP115TestAccess::hasOrigin( plotter ) );
	plotter.gputc( 0x12 );
	assert( CGP115TestAccess::hasOrigin( plotter ) );
	assert( CGP115TestAccess::originX( plotter ) == 0 );
	assert( CGP115TestAccess::originY( plotter ) == initialY );

	plotter.gputc( 0x11 );
	plotter.gputc( 0x0A );
	const int nextY = CGP115TestAccess::penY( plotter );
	assert( nextY != initialY );
	plotter.gputc( 0x12 );
	assert( CGP115TestAccess::originY( plotter ) == initialY );
	plotter.gputc( 'A' );
	assert( CGP115TestAccess::graphics( plotter ) );
	assert( CGP115TestAccess::hasOrigin( plotter ) );
	plotter.gputc( 0x0D );
	assert( !CGP115TestAccess::graphics( plotter ) );
	assert( !CGP115TestAccess::hasOrigin( plotter ) );
	assert( CGP115TestAccess::penX( plotter ) == 0 );
	assert( CGP115TestAccess::penY( plotter ) == nextY + ( CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR ? 24 : 0 ) );

	const int resumeY = CGP115TestAccess::penY( plotter );
	plotter.gputc( 0x12 );
	assert( CGP115TestAccess::hasOrigin( plotter ) );
	assert( CGP115TestAccess::originX( plotter ) == 0 );
	assert( CGP115TestAccess::originY( plotter ) == resumeY );
	plotter.gprint( "AIH" );
	assert( CGP115TestAccess::graphics( plotter ) );
	assert( CGP115TestAccess::hasOrigin( plotter ) );
	plotter.gputc( 0x0D );
	assert( !CGP115TestAccess::graphics( plotter ) );
	assert( !CGP115TestAccess::hasOrigin( plotter ) );

	std::ostringstream lineFeedOutput;
	TestPlotter lineFeed( lineFeedOutput );
	CGP115TestAccess::setPen( lineFeed, 60, 120 );
	lineFeed.gputc( 0x12 );
	lineFeed.gprint( "A" );
	assert( CGP115TestAccess::penX( lineFeed ) == 60 );
	lineFeed.gputc( 0x0A );
	assert( !CGP115TestAccess::graphics( lineFeed ) );
	assert( CGP115TestAccess::penX( lineFeed ) == 0 );
}

void testGraphicsPosition()
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gprint( "!!\n" );
	const int originX = CGP115TestAccess::penX( plotter );
	const int originY = CGP115TestAccess::penY( plotter );
	assert( originX != 0 && originY != 0 );
	plotter.gputc( 0x12 );
	std::vector<byte> before( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.gprint( "H\r" );
	assert( CGP115TestAccess::penX( plotter ) == 0 );
	assert( CGP115TestAccess::penY( plotter ) == originY );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	plotter.gputc( 0x11 );
	plotter.gprint( "!!" );
	plotter.gputc( 0x12 );
	before.assign( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.gprint( "I123" );
	assert( CGP115TestAccess::originX( plotter ) == 0 );
	assert( CGP115TestAccess::graphics( plotter ) );
	plotter.gputc( 0x0D );
	assert( CGP115TestAccess::originX( plotter ) == originX );
	assert( CGP115TestAccess::originY( plotter ) == originY );
	assert( CGP115TestAccess::penX( plotter ) == originX );
	assert( CGP115TestAccess::penY( plotter ) == originY );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );

	plotter.gputc( 0x11 );
	plotter.gprint( "!\n" );
	assert( CGP115TestAccess::penX( plotter ) != originX );
	assert( CGP115TestAccess::penY( plotter ) != originY );
	plotter.gputc( 0x12 );
	before.assign( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.gprint( "H123\r" );
	assert( CGP115TestAccess::penX( plotter ) == originX );
	assert( CGP115TestAccess::penY( plotter ) == originY );
	assert( CGP115TestAccess::graphics( plotter ) );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	assert( plotter.pages == 0 );
	plotter.gputc( 0x11 );
	plotter.gputc( 0x09 );
	assert( CGP115TestAccess::penX( plotter ) == 84 );

	std::ostringstream blankOutput;
	TestPlotter blank( blankOutput );
	blank.gputc( 0x12 );
	blank.gprint( "I\rH\r" );
	blank.eject();
	assert( blank.pages == 0 );
}

void testGraphicsColor( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gputc( 0x12 );
	const Bitmap::Color colors[] = { Bitmap::Black, Bitmap::Blue, Bitmap::Green, Bitmap::Red };
	for ( int i = 0; i < 4; ++i )
	{
		plotter.gputc( 'C' );
		plotter.gputc( byte( '0' + i ) );
		plotter.gputc( 0x0D );
		plotter.bitmap.clear();
		plotter.bitmap.set( 0, 0 );
		assert( plotter.bitmap.bitmap[0] == colors[i] << 4 );
		plotter.rotatePens();
		plotter.bitmap.clear();
		plotter.bitmap.set( 0, 0 );
		assert( plotter.bitmap.bitmap[0] == colors[( i + 1 ) % 4] << 4 );
	}

	plotter.gprint( "C2" );
	plotter.bitmap.clear();
	plotter.bitmap.set( 0, 0 );
	assert( plotter.bitmap.bitmap[0] == Bitmap::Black << 4 );
	plotter.gputc( 0x0D );
	plotter.gprint( "C\rC4\rC01\rC-1\r" );
	assert( errors.str() ==
		"Invalid graphics color command: \"C\" 43\n"
		"Invalid graphics color command: \"C4\" 43 34\n"
		"Invalid graphics color command: \"C01\" 43 30 31\n"
		"Invalid graphics color command: \"C-1\" 43 2d 31\n" );
	plotter.bitmap.clear();
	plotter.bitmap.set( 0, 0 );
	assert( plotter.bitmap.bitmap[0] == Bitmap::Green << 4 );
	assert( CGP115TestAccess::graphics( plotter ) );
	errors.str( "" );
}

void testGraphicsDraw( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gprint( " \n" );
	plotter.bitmap.clear();
	const int originX = CGP115TestAccess::penX( plotter );
	const int originY = CGP115TestAccess::penY( plotter );
	plotter.gputc( 0x12 );
	plotter.gprint( "I\rC1\rD4,3,7,-2" );
	assert( CGP115TestAccess::penX( plotter ) == originX );
	assert( CGP115TestAccess::penY( plotter ) == originY );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, originX ),
		CGP115TestAccess::pixelY( plotter, originY ) ) == Bitmap::White );
	plotter.gputc( 0x0D );
	assert( CGP115TestAccess::penX( plotter ) == originX + 7 );
	assert( CGP115TestAccess::penY( plotter ) == originY + 2 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, originX ),
		CGP115TestAccess::pixelY( plotter, originY ) ) == Bitmap::Blue );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, originX + 4 ),
		CGP115TestAccess::pixelY( plotter, originY - 3 ) ) == Bitmap::Blue );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, originX + 7 ),
		CGP115TestAccess::pixelY( plotter, originY + 2 ) ) == Bitmap::Blue );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, originX ) + 22,
		CGP115TestAccess::pixelY( plotter, originY ) - 2 ) == Bitmap::Blue );
	plotter.gprint( "D-3,+2,0,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == originX );
	assert( CGP115TestAccess::penY( plotter ) == originY );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, originX - 3 ),
		CGP115TestAccess::pixelY( plotter, originY - 2 ) ) == Bitmap::Blue );
	assert( errors.str().empty() );

	plotter.gprint( "D1,2,3\r" );
	assert( CGP115TestAccess::penX( plotter ) == originX + 1 );
	assert( CGP115TestAccess::penY( plotter ) == originY - 2 );
	assert( errors.str().find( "Invalid graphics draw command:" ) != std::string::npos );
	errors.str( "" );
	plotter.gprint( "D1,1,1000,1\rD+,-3\rD1,2,\rD\r" );
	assert( CGP115TestAccess::penX( plotter ) == originX + 1 );
	assert( CGP115TestAccess::penY( plotter ) == originY - 2 );
	assert( errors.str() ==
		"Invalid graphics draw command: \"D1,1,1000,1\" 44 31 2c 31 2c 31 30 30 30 2c 31\n"
		"Invalid graphics draw command: \"D+,-3\" 44 2b 2c 2d 33\n"
		"Invalid graphics draw command: \"D1,2,\" 44 31 2c 32 2c\n"
		"Invalid graphics draw command: \"D\" 44\n" );
	errors.str( "" );

	std::ostringstream clippedOutput;
	TestPlotter clipped( clippedOutput );
	clipped.gputc( 0x0A );
	clipped.gputc( 0x12 );
	clipped.gprint( "C3\rD999,0\r" );
	assert( CGP115TestAccess::penX( clipped ) == 999 );
	const int y = CGP115TestAccess::pixelY( clipped, 24 );
	assert( pixel( clipped, 9, y ) == Bitmap::White );
	assert( pixel( clipped, 10, y ) == Bitmap::Red );
	assert( pixel( clipped, 1929, y ) == Bitmap::Red );
	assert( pixel( clipped, 1930, y ) == Bitmap::White );
	clipped.gprint( "D-999,0\r" );
	assert( CGP115TestAccess::penX( clipped ) == -999 );
	std::vector<byte> before( clipped.bitmap.bitmap, clipped.bitmap.bitmap + clipped.bitmap.size );
	clipped.gprint( "D-998,0\r" );
	assert( CGP115TestAccess::penX( clipped ) == -998 );
	assert( std::memcmp( &before[0], clipped.bitmap.bitmap, clipped.bitmap.size ) == 0 );
	clipped.gprint( "H\rD0,999,0,-999\r" );
	assert( CGP115TestAccess::penX( clipped ) == 0 );
	assert( CGP115TestAccess::penY( clipped ) == 1023 );
	assert( pixel( clipped, 10, 47 ) == Bitmap::White );
	assert( pixel( clipped, 10, 48 ) == Bitmap::Red );
	assert( pixel( clipped, 10, 3503 ) == Bitmap::Red );
	assert( pixel( clipped, 10, 3504 ) == Bitmap::White );
	clipped.eject();
	assert( clipped.pages == 1 );
	assert( errors.str().empty() );

	std::ostringstream dotOutput;
	TestPlotter dot( dotOutput );
	dot.gputc( 0x12 );
	dot.gprint( "D1000,0\r" );
	assert( CGP115TestAccess::penX( dot ) == 0 );
	dot.eject();
	assert( dot.pages == 0 );
	assert( errors.str() == "Invalid graphics draw command: \"D1000,0\" 44 31 30 30 30 2c 30\n" );
	errors.str( "" );
	dot.gprint( "D0,0\r" );
	dot.eject();
	assert( dot.pages == 1 );
}

void testGraphicsRelativeDraw( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gprint( " \n\n\n\n\n" );
	plotter.bitmap.clear();
	const int startX = CGP115TestAccess::penX( plotter );
	const int startY = CGP115TestAccess::penY( plotter );
	assert( startX == 12 && startY == 120 );
	plotter.gputc( 0x12 );
	plotter.gprint( "C2\rJ0,100,100,0,0,-100,-100,0" );
	assert( CGP115TestAccess::penX( plotter ) == startX );
	assert( CGP115TestAccess::penY( plotter ) == startY );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, startX ),
		CGP115TestAccess::pixelY( plotter, startY ) ) == Bitmap::White );
	plotter.gputc( 0x0D );
	assert( CGP115TestAccess::penX( plotter ) == startX );
	assert( CGP115TestAccess::penY( plotter ) == startY );
	for ( int i = 0; i <= 100; ++i )
	{
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, startX + i ),
			CGP115TestAccess::pixelY( plotter, startY ) ) == Bitmap::Green );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, startX + i ),
			CGP115TestAccess::pixelY( plotter, startY - 100 ) ) == Bitmap::Green );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, startX ),
			CGP115TestAccess::pixelY( plotter, startY - i ) ) == Bitmap::Green );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, startX + 100 ),
			CGP115TestAccess::pixelY( plotter, startY - i ) ) == Bitmap::Green );
	}
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, startX + 50 ),
		CGP115TestAccess::pixelY( plotter, startY - 50 ) ) == Bitmap::White );
	assert( errors.str().empty() );

	plotter.gprint( "H\rJ999,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == 999 );
	plotter.gprint( "J-999,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == 0 );
	assert( CGP115TestAccess::penY( plotter ) == startY );
	assert( pixel( plotter, 1929, CGP115TestAccess::pixelY( plotter, startY ) ) == Bitmap::Green );
	assert( pixel( plotter, 1930, CGP115TestAccess::pixelY( plotter, startY ) ) == Bitmap::White );

	plotter.gprint( "J2,-3,4\r" );
	assert( CGP115TestAccess::penX( plotter ) == 2 );
	assert( CGP115TestAccess::penY( plotter ) == startY + 3 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 2 ),
		CGP115TestAccess::pixelY( plotter, startY + 3 ) ) == Bitmap::Green );
	assert( errors.str() == "Invalid graphics draw command: \"J2,-3,4\" 4a 32 2c 2d 33 2c 34\n" );
	errors.str( "" );
	plotter.gprint( "J1000,0\rJ\r" );
	assert( CGP115TestAccess::penX( plotter ) == 2 );
	assert( CGP115TestAccess::penY( plotter ) == startY + 3 );
	assert( errors.str() ==
		"Invalid graphics draw command: \"J1000,0\" 4a 31 30 30 30 2c 30\n"
		"Invalid graphics draw command: \"J\" 4a\n" );
	errors.str( "" );
}

void testGraphicsMove( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gprint( "\n\n\n\n\n" );
	plotter.gputc( 0x12 );
	std::vector<byte> before( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.gprint( "M10,-5" );
	assert( CGP115TestAccess::penX( plotter ) == 0 );
	assert( CGP115TestAccess::penY( plotter ) == 120 );
	plotter.gputc( 0x0D );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( CGP115TestAccess::penY( plotter ) == 125 );
	plotter.gprint( "I\rM5,10\r" );
	assert( CGP115TestAccess::penX( plotter ) == 15 );
	assert( CGP115TestAccess::penY( plotter ) == 115 );
	plotter.gprint( "R-2,+3\rR+7,-2\r" );
	assert( CGP115TestAccess::penX( plotter ) == 20 );
	assert( CGP115TestAccess::penY( plotter ) == 114 );
	plotter.gprint( "M-3,-4\r" );
	assert( CGP115TestAccess::penX( plotter ) == 7 );
	assert( CGP115TestAccess::penY( plotter ) == 129 );
	plotter.gprint( "M999,-999\r" );
	assert( CGP115TestAccess::penX( plotter ) == 1009 );
	assert( CGP115TestAccess::penY( plotter ) == 1124 );
	plotter.gprint( "R-999,+999\r" );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( CGP115TestAccess::penY( plotter ) == 125 );
	plotter.gprint( "M5,10,-3,+4,2,-6" );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( CGP115TestAccess::penY( plotter ) == 125 );
	plotter.gputc( 0x0D );
	assert( CGP115TestAccess::penX( plotter ) == 12 );
	assert( CGP115TestAccess::penY( plotter ) == 131 );
	plotter.gprint( "R+7,-2,-4,+3,0,-1\r" );
	assert( CGP115TestAccess::penX( plotter ) == 15 );
	assert( CGP115TestAccess::penY( plotter ) == 131 );
	plotter.gprint( "R999,0,999,0,-999,0,-999,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == 15 );
	assert( CGP115TestAccess::penY( plotter ) == 131 );
	plotter.gprint( "M999,-999,-999,999,0,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( CGP115TestAccess::penY( plotter ) == 125 );
	assert( CGP115TestAccess::originX( plotter ) == 10 );
	assert( CGP115TestAccess::originY( plotter ) == 125 );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	plotter.eject();
	assert( plotter.pages == 0 );
	assert( errors.str().empty() );

	plotter.gprint( "M\rM1,\rM2,2!\rR-\rR1000,1\r" );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( CGP115TestAccess::penY( plotter ) == 125 );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	assert( errors.str() ==
		"Invalid graphics move command: \"M\" 4d\n"
		"Invalid graphics move command: \"M1,\" 4d 31 2c\n"
		"Invalid graphics move command: \"M2,2!\" 4d 32 2c 32 21\n"
		"Invalid graphics move command: \"R-\" 52 2d\n"
		"Invalid graphics move command: \"R1000,1\" 52 31 30 30 30 2c 31\n" );
	errors.str( "" );

	plotter.gprint( "M2,2,3\r" );
	assert( CGP115TestAccess::penX( plotter ) == 12 );
	assert( CGP115TestAccess::penY( plotter ) == 123 );
	plotter.gprint( "R1,-1,1000,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == 13 );
	assert( CGP115TestAccess::penY( plotter ) == 124 );
	plotter.gprint( "R1,1,\r" );
	assert( CGP115TestAccess::penX( plotter ) == 14 );
	assert( CGP115TestAccess::penY( plotter ) == 123 );
	assert( errors.str() ==
		"Invalid graphics move command: \"M2,2,3\" 4d 32 2c 32 2c 33\n"
		"Invalid graphics move command: \"R1,-1,1000,0\" 52 31 2c 2d 31 2c 31 30 30 30 2c 30\n"
		"Invalid graphics move command: \"R1,1,\" 52 31 2c 31 2c\n" );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	errors.str( "" );
	plotter.gprint( "M0,0\r" );

	plotter.gprint( "C1\rM5,10\rR2,-3\rJ4,0\r" );
	assert( CGP115TestAccess::penX( plotter ) == 21 );
	assert( CGP115TestAccess::penY( plotter ) == 118 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 17 ),
		CGP115TestAccess::pixelY( plotter, 118 ) ) == Bitmap::Blue );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 16 ),
		CGP115TestAccess::pixelY( plotter, 118 ) ) == Bitmap::White );
	plotter.gprint( "H\r" );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( CGP115TestAccess::penY( plotter ) == 125 );
	plotter.eject();
	assert( plotter.pages == 1 );
	assert( errors.str().empty() );
}

void testGraphicsText( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gputc( 0x12 );
	plotter.gprint( "S0\rC1\r" );
	assert( CGP115TestAccess::characterSize( plotter ) == 1 );
	const int endX[] = { 106, 100, 94, 100 };
	const int endY[] = { 150, 156, 150, 144 };
	const int firstX[] = { 104, 100, 96, 100 };
	const int firstY[] = { 150, 154, 150, 146 };
	const int secondX[] = { 100, 106, 100, 94 };
	const int secondY[] = { 144, 150, 156, 150 };
	for ( int direction = 0; direction < 4; ++direction )
	{
		plotter.gputc( 'Q' );
		plotter.gputc( byte( '0' + direction ) );
		plotter.gputc( 0x0D );
		plotter.gprint( "M100,-150\r" );
		plotter.bitmap.clear();
		plotter.gprint( "PL" );
		assert( CGP115TestAccess::penX( plotter ) == 100 );
		assert( CGP115TestAccess::penY( plotter ) == 150 );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 100 ),
			CGP115TestAccess::pixelY( plotter, 150 ) ) == Bitmap::White );
		plotter.gputc( 0x0D );
		assert( CGP115TestAccess::penX( plotter ) == endX[direction] );
		assert( CGP115TestAccess::penY( plotter ) == endY[direction] );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, firstX[direction] ),
			CGP115TestAccess::pixelY( plotter, firstY[direction] ) ) == Bitmap::Blue );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, secondX[direction] ),
			CGP115TestAccess::pixelY( plotter, secondY[direction] ) ) == Bitmap::Blue );
		assert( CGP115TestAccess::graphics( plotter ) );
	}
	plotter.gprint( "Q1\rM100,-150\rP A \r" );
	assert( CGP115TestAccess::penX( plotter ) == 100 );
	assert( CGP115TestAccess::penY( plotter ) == 168 );
	plotter.gprint( "P\r" );
	assert( CGP115TestAccess::penY( plotter ) == 168 );

	plotter.gprint( "S1\r" );
	assert( CGP115TestAccess::characterSize( plotter ) == 2 );
	plotter.gprint( "S63\r" );
	assert( CGP115TestAccess::characterSize( plotter ) == 64 );
	plotter.gprint( "Q0\rM0,-600\r" );
	plotter.bitmap.clear();
	plotter.gprint( "PL\r" );
	assert( CGP115TestAccess::penX( plotter ) == 384 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 256 ),
		CGP115TestAccess::pixelY( plotter, 600 ) ) == Bitmap::Blue );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 0 ),
		CGP115TestAccess::pixelY( plotter, 216 ) ) == Bitmap::Blue );
	plotter.gprint( "S\r" );
	assert( CGP115TestAccess::characterSize( plotter ) == 1 );
	plotter.gprint( "S64\rS-1\rS!\rQ4\rQ\rQ00\r" );
	assert( CGP115TestAccess::characterSize( plotter ) == 1 );
	assert( errors.str() ==
		"Invalid graphics size command: \"S64\" 53 36 34\n"
		"Invalid graphics size command: \"S-1\" 53 2d 31\n"
		"Invalid graphics size command: \"S!\" 53 21\n"
		"Invalid graphics direction command: \"Q4\" 51 34\n"
		"Invalid graphics direction command: \"Q\" 51\n"
		"Invalid graphics direction command: \"Q00\" 51 30 30\n" );
	errors.str( "" );
	plotter.gprint( "Q1\rM100,-150\r" );
	plotter.bitmap.clear();
	plotter.gputc( 0x11 );
	plotter.gputc( 'L' );
	assert( CGP115TestAccess::penX( plotter ) == 106 );
	assert( CGP115TestAccess::penY( plotter ) == 150 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 100 ),
		CGP115TestAccess::pixelY( plotter, 144 ) ) == Bitmap::Blue );

	std::ostringstream clippedOutput;
	TestPlotter clipped( clippedOutput );
	clipped.gputc( 0x12 );
	clipped.gprint( "S0\rM999,0\rPL\r" );
	assert( CGP115TestAccess::penX( clipped ) == 1005 );
	clipped.eject();
	assert( clipped.pages == 0 );
	clipped.gprint( "M479,-10\rPL\r" );
	assert( pixel( clipped, 1929, CGP115TestAccess::pixelY( clipped, 10 ) ) == Bitmap::Black );
	assert( pixel( clipped, 1930, CGP115TestAccess::pixelY( clipped, 10 ) ) == Bitmap::White );
	clipped.eject();
	assert( clipped.pages == 1 );
	assert( errors.str().empty() );
}

void testGraphicsLineStyle( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gputc( 0x12 );
	assert( CGP115TestAccess::lineStyle( plotter ) == 0 );
	const int y = CGP115TestAccess::pixelY( plotter, 100 );
	for ( int style = 1; style <= 15; ++style )
	{
		plotter.bitmap.clear();
		plotter.gprint( "M0,-100\rL" );
		std::ostringstream number;
		number << style;
		plotter.gprint( number.str().c_str() );
		assert( CGP115TestAccess::lineStyle( plotter ) == ( style == 1 ? 0 : style - 1 ) );
		plotter.gprint( "\rD80,-100\r" );
		assert( CGP115TestAccess::lineStyle( plotter ) == style );
		for ( int i = 0; i < 320; ++i )
		{
			const byte expected = ( i / ( 4 * ( style + 1 ) ) ) % 2 ? Bitmap::White : Bitmap::Black;
			assert( pixel( plotter, 10 + i, y ) == expected );
		}
		assert( CGP115TestAccess::penX( plotter ) == 80 );
		assert( CGP115TestAccess::penY( plotter ) == 100 );
	}

	plotter.bitmap.clear();
	plotter.gprint( "L1\rM10,-10\rJ0,-80\r" );
	const int x = CGP115TestAccess::pixelX( plotter, 10 );
	const int y0 = CGP115TestAccess::pixelY( plotter, 10 );
	for ( int i = 0; i < 320; ++i )
		assert( pixel( plotter, x, y0 + i ) == ( ( i / 8 ) % 2 ? Bitmap::White : Bitmap::Black ) );

	plotter.bitmap.clear();
	plotter.gprint( "L1\rM10,-100\rJ10,-10\r" );
	for ( int i = 0; i < 10; ++i )
	{
		const int distanceBand = int( sqrt( 2.0 ) * i / 2 );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 10 + i ),
			CGP115TestAccess::pixelY( plotter, 100 + i ) )
			== ( distanceBand % 2 ? Bitmap::White : Bitmap::Black ) );
	}

	plotter.bitmap.clear();
	plotter.setWeight( 3 );
	plotter.gprint( "L1\rM80,-100\rJ-80,0\r" );
	for ( int i = 0; i < 320; ++i )
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 80 ) - i, y + 6 )
			== ( ( i / 8 ) % 2 ? Bitmap::White : Bitmap::Black ) );
	plotter.setWeight( 1 );

	plotter.bitmap.clear();
	plotter.gprint( "L1\rM-3,-100\rJ20,0\r" );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 0 ), y ) == Bitmap::White );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 1 ), y ) == Bitmap::Black );

	plotter.bitmap.clear();
	plotter.gprint( "L1\rM-9,-100\rJ2,0,10,0\r" );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 0 ) + 1, y )
		== ( CGP115_DASH_PHASE_MODE == 0 ? Bitmap::White : Bitmap::Black ) );

	plotter.bitmap.clear();
	plotter.gprint( "L1\rM10,-100\rJ3,0,3,0\r" );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 13 ) + 1, y )
		== ( CGP115_DASH_PHASE_MODE == 0 ? Bitmap::Black : Bitmap::White ) );
	plotter.bitmap.clear();
	plotter.gprint( "L1\rM10,-100\rJ3,0\rJ3,0\r" );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 13 ) + 1, y )
		== ( CGP115_DASH_PHASE_MODE == 2 ? Bitmap::White : Bitmap::Black ) );
	plotter.bitmap.clear();
	plotter.gprint( "L1\rM10,-100\rJ3,0\rR10,0,0,0\rJ3,0\r" );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 23 ) + 1, y )
		== ( CGP115_DASH_PHASE_MODE == 2 ? Bitmap::White : Bitmap::Black ) );

	plotter.bitmap.clear();
	plotter.gprint( "L1\rS0\rM100,-100\rPL\r" );
	std::vector<byte> glyph( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.bitmap.clear();
	plotter.gprint( "L0\rM100,-100\rPL\r" );
	assert( std::memcmp( &glyph[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	plotter.gprint( "L16\rL-1\rL\rL1!\r" );
	assert( CGP115TestAccess::lineStyle( plotter ) == 0 );
	assert( errors.str() ==
		"Invalid graphics line style command: \"L16\" 4c 31 36\n"
		"Invalid graphics line style command: \"L-1\" 4c 2d 31\n"
		"Invalid graphics line style command: \"L\" 4c\n"
		"Invalid graphics line style command: \"L1!\" 4c 31 21\n" );
	errors.str( "" );

	std::ostringstream blankOutput;
	TestPlotter blank( blankOutput );
	blank.gputc( 0x12 );
	blank.gprint( "L1\rM-3,-100\rJ3,0\r" );
	blank.eject();
	assert( blank.pages == 0 );
	assert( errors.str().empty() );
}

void testGraphicsAxis( std::ostringstream &errors )
{
	std::ostringstream output;
	TestPlotter plotter( output );
	plotter.gputc( 0x12 );
	plotter.gprint( "C2\rL1\rM100,-200\rX+1,+10,+3" );
	assert( CGP115TestAccess::penX( plotter ) == 100 );
	assert( CGP115TestAccess::penY( plotter ) == 200 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 100 ),
		CGP115TestAccess::pixelY( plotter, 200 ) ) == Bitmap::White );
	plotter.gputc( 0x0D );
	assert( CGP115TestAccess::penX( plotter ) == 130 );
	assert( CGP115TestAccess::penY( plotter ) == 200 );
	for ( int i = 0; i <= 30; ++i )
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 100 + i ),
			CGP115TestAccess::pixelY( plotter, 200 ) ) == Bitmap::Green );
	for ( int tick = 100; tick <= 130; tick += 10 )
	{
		for ( int offset = -2; offset <= 2; ++offset )
			assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, tick ),
				CGP115TestAccess::pixelY( plotter, 200 + offset ) ) == Bitmap::Green );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, tick ),
			CGP115TestAccess::pixelY( plotter, 197 ) ) == Bitmap::White );
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, tick ),
			CGP115TestAccess::pixelY( plotter, 203 ) ) == Bitmap::White );
	}
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 105 ),
		CGP115TestAccess::pixelY( plotter, 198 ) ) == Bitmap::White );

	plotter.bitmap.clear();
	plotter.gprint( "X0,5,3\r" );
	assert( CGP115TestAccess::penX( plotter ) == 130 );
	assert( CGP115TestAccess::penY( plotter ) == 185 );
	for ( int tick = 185; tick <= 200; tick += 5 )
		for ( int offset = -2; offset <= 2; ++offset )
			assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 130 + offset ),
				CGP115TestAccess::pixelY( plotter, tick ) ) == Bitmap::Green );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 127 ),
		CGP115TestAccess::pixelY( plotter, 190 ) ) == Bitmap::White );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 133 ),
		CGP115TestAccess::pixelY( plotter, 190 ) ) == Bitmap::White );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 128 ),
		CGP115TestAccess::pixelY( plotter, 192 ) ) == Bitmap::White );

	plotter.bitmap.clear();
	plotter.gprint( "X1,-10,2\r" );
	assert( CGP115TestAccess::penX( plotter ) == 110 );
	assert( CGP115TestAccess::penY( plotter ) == 185 );
	for ( int tick = 110; tick <= 130; tick += 10 )
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, tick ),
			CGP115TestAccess::pixelY( plotter, 183 ) ) == Bitmap::Green );
	plotter.bitmap.clear();
	plotter.gprint( "X0,-5,2\r" );
	assert( CGP115TestAccess::penX( plotter ) == 110 );
	assert( CGP115TestAccess::penY( plotter ) == 195 );
	for ( int tick = 185; tick <= 195; tick += 5 )
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 108 ),
			CGP115TestAccess::pixelY( plotter, tick ) ) == Bitmap::Green );
	assert( CGP115TestAccess::originX( plotter ) == 0 );
	assert( CGP115TestAccess::originY( plotter ) == 0 );
	assert( errors.str().empty() );

	std::vector<byte> before( plotter.bitmap.bitmap, plotter.bitmap.bitmap + plotter.bitmap.size );
	plotter.gprint( "X2,1,1\rX1,0,1\rX0,1,0\rX1,1,-1\rX1,1,256\rX1,1000,1\rX1,1\rX1,1,1,2\r" );
	assert( CGP115TestAccess::penX( plotter ) == 110 );
	assert( CGP115TestAccess::penY( plotter ) == 195 );
	assert( std::memcmp( &before[0], plotter.bitmap.bitmap, plotter.bitmap.size ) == 0 );
	const std::string invalid = errors.str();
	assert( std::count( invalid.begin(), invalid.end(), '\n' ) == 8 );
	assert( invalid.find( "Invalid graphics axis command:" ) != std::string::npos );
	errors.str( "" );

	plotter.bitmap.clear();
	plotter.gprint( "M-5,-200\rX1,5,3\r" );
	assert( CGP115TestAccess::penX( plotter ) == 10 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, -1 ),
		CGP115TestAccess::pixelY( plotter, 200 ) ) == Bitmap::White );
	for ( int tick = 0; tick <= 10; tick += 5 )
		assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, tick ),
			CGP115TestAccess::pixelY( plotter, 198 ) ) == Bitmap::Green );
	plotter.gprint( "M100,-200\rX0,999,255\r" );
	assert( CGP115TestAccess::penX( plotter ) == 100 );
	assert( CGP115TestAccess::penY( plotter ) == -254545 );
	assert( pixel( plotter, CGP115TestAccess::pixelX( plotter, 100 ),
		CGP115TestAccess::pixelY( plotter, 0 ) ) == Bitmap::Green );
	assert( errors.str().empty() );

	std::ostringstream blankOutput;
	TestPlotter blank( blankOutput );
	blank.gputc( 0x12 );
	blank.gprint( "M999,-999\rX1,1,1\r" );
	assert( CGP115TestAccess::penX( blank ) == 1000 );
	assert( CGP115TestAccess::penY( blank ) == 999 );
	blank.eject();
	assert( blank.pages == 0 );
	CGP115TestAccess::setPen( blank, std::numeric_limits<int>::max(), 200 );
	blank.gprint( "X0,1,1\r" );
	assert( CGP115TestAccess::penY( blank ) == 199 );
	assert( errors.str().empty() );
	blank.gprint( "X1,1,1\r" );
	assert( CGP115TestAccess::penX( blank ) == std::numeric_limits<int>::max() );
	assert( CGP115TestAccess::penY( blank ) == 199 );
	assert( errors.str() == "Invalid graphics axis command: \"X1,1,1\" 58 31 2c 31 2c 31\n" );
	errors.str( "" );
}

void testGraphicsWhitespace( std::ostringstream &errors )
{
	std::ostringstream spacedOutput, referenceOutput;
	TestPlotter spaced( spacedOutput );
	TestPlotter reference( referenceOutput );
	spaced.gputc( 0x12 );
	reference.gputc( 0x12 );
	spaced.gprint( " \t \r S 1 \r Q 2 \r L 1 \r C 2 \r M 1 0 , - 2 0 \r"
		" I \r R + 2 , - 3 \r D 5 , 0 \r J + 2 , - 1 \r X 1 , 2 , 2 \r H \r" );
	reference.gprint( "S1\rQ2\rL1\rC2\rM10,-20\rI\rR+2,-3\rD5,0\rJ+2,-1\rX1,2,2\rH\r" );
	assert( CGP115TestAccess::penX( spaced ) == CGP115TestAccess::penX( reference ) );
	assert( CGP115TestAccess::penY( spaced ) == CGP115TestAccess::penY( reference ) );
	assert( CGP115TestAccess::originX( spaced ) == CGP115TestAccess::originX( reference ) );
	assert( CGP115TestAccess::originY( spaced ) == CGP115TestAccess::originY( reference ) );
	assert( CGP115TestAccess::characterSize( spaced ) == CGP115TestAccess::characterSize( reference ) );
	assert( CGP115TestAccess::lineStyle( spaced ) == CGP115TestAccess::lineStyle( reference ) );
	assert( spaced.bitmap.size == reference.bitmap.size );
	assert( std::memcmp( spaced.bitmap.bitmap, reference.bitmap.bitmap, spaced.bitmap.size ) == 0 );
	assert( errors.str().empty() );

	spaced.gprint( "M 1  " );
	spaced.gputc( 0x08 );
	spaced.gprint( "2 , 3 \r" );
	assert( CGP115TestAccess::penX( spaced ) == 22 );
	assert( CGP115TestAccess::penY( spaced ) == 17 );
	spaced.gprint( " M 1 , 2 \n" );
	assert( CGP115TestAccess::penX( spaced ) == 11 );
	assert( CGP115TestAccess::penY( spaced ) == 18 );
	spaced.gprint( " \t A extra \r" );
	assert( !CGP115TestAccess::graphics( spaced ) );

	std::ostringstream textOutput, textReferenceOutput;
	TestPlotter text( textOutput );
	TestPlotter textReference( textReferenceOutput );
	text.gputc( 0x12 );
	textReference.gputc( 0x12 );
	text.gprint( "S\rM0,-100\r  P  A" );
	text.gputc( 0x09 );
	text.gputc( 0x0B );
	text.gputc( 0x0C );
	text.gputc( 0x1F );
	text.gputc( 0x00 );
	text.gprint( " B  \r" );
	textReference.gprint( "S\rM0,-100\rP  A B  \r" );
	assert( CGP115TestAccess::penX( text ) == 42 );
	assert( CGP115TestAccess::penX( text ) == CGP115TestAccess::penX( textReference ) );
	assert( CGP115TestAccess::penY( text ) == CGP115TestAccess::penY( textReference ) );
	assert( std::memcmp( text.bitmap.bitmap, textReference.bitmap.bitmap, text.bitmap.size ) == 0 );
	assert( errors.str().empty() );

	text.gprint( "M0,-100\r P A  " );
	text.gputc( 0x08 );
	text.gputc( 0x0D );
	assert( CGP115TestAccess::penX( text ) == 18 );
	assert( errors.str().empty() );
}

void testGraphicsCommandChaining( std::ostringstream &errors )
{
	std::ostringstream chainedOutput, referenceOutput;
	TestPlotter chained( chainedOutput );
	TestPlotter reference( referenceOutput );
	chained.gputc( 0x12 );
	reference.gputc( 0x12 );
	chained.gprint( " S0 C1 M50,-200 I R10,10" );
	assert( CGP115TestAccess::penX( chained ) == 0 );
	assert( CGP115TestAccess::penY( chained ) == 0 );
	chained.gputc( 0x0D );
	reference.gprint( "S0\rC1\rM50,-200\rI\rR10,10\r" );
	assert( CGP115TestAccess::penX( chained ) == 60 );
	assert( CGP115TestAccess::penY( chained ) == 190 );

	chained.gprint( "HX1,25,10" );
	assert( CGP115TestAccess::penX( chained ) == 60 );
	assert( CGP115TestAccess::penY( chained ) == 190 );
	chained.gputc( 0x0D );
	reference.gprint( "H\rX1,25,10\r" );
	assert( CGP115TestAccess::penX( chained ) == 300 );
	assert( CGP115TestAccess::penY( chained ) == 200 );
	assert( std::memcmp( chained.bitmap.bitmap, reference.bitmap.bitmap, chained.bitmap.size ) == 0 );

	chained.gprint( " S1 Q1 M100,-100 P A  M1 P " );
	chained.gputc( 0x1F );
	chained.gputc( 0x0D );
	reference.gprint( "S1\rQ1\rM100,-100\rP A  M1 P \r" );
	assert( CGP115TestAccess::graphics( chained ) );
	assert( CGP115TestAccess::penX( chained ) == CGP115TestAccess::penX( reference ) );
	assert( CGP115TestAccess::penY( chained ) == CGP115TestAccess::penY( reference ) );
	assert( std::memcmp( chained.bitmap.bitmap, reference.bitmap.bitmap, chained.bitmap.size ) == 0 );
	assert( errors.str().empty() );

	chained.gprint( "S0M10,-20PAP" );
	chained.gputc( 0x08 );
	chained.gprint( "X\r" );
	reference.gprint( "S0\rM10,-20\rPAX\r" );
	assert( CGP115TestAccess::graphics( chained ) );
	assert( CGP115TestAccess::penX( chained ) == CGP115TestAccess::penX( reference ) );
	assert( CGP115TestAccess::penY( chained ) == CGP115TestAccess::penY( reference ) );
	assert( std::memcmp( chained.bitmap.bitmap, reference.bitmap.bitmap, chained.bitmap.size ) == 0 );
	chained.gprint( "S1P" );
	chained.gputc( 0x08 );
	chained.gprint( "H\n" );
	reference.gprint( "S1\rH\r" );
	assert( CGP115TestAccess::penX( chained ) == CGP115TestAccess::penX( reference ) );
	assert( CGP115TestAccess::penY( chained ) == CGP115TestAccess::penY( reference ) );
	assert( errors.str().empty() );

	std::ostringstream invalidOutput;
	TestPlotter invalid( invalidOutput );
	invalid.gputc( 0x12 );
	invalid.gprint( "M2,X1,5,1\r" );
	assert( errors.str() == "Invalid graphics move command: \"M2,\" 4d 32 2c\n" );
	assert( CGP115TestAccess::penX( invalid ) == 5 );
	errors.str( "" );
	invalid.gprint( "M3,4zM5,6\r" );
	assert( errors.str() == "Graphics command not implemented: \"z\" 7a\n" );
	assert( CGP115TestAccess::penX( invalid ) == 5 );
	assert( CGP115TestAccess::penY( invalid ) == -6 );
	errors.str( "" );

	std::ostringstream exitOutput, textOutput;
	TestPlotter exitPlotter( exitOutput );
	TestPlotter text( textOutput );
	exitPlotter.gputc( 0x12 );
	text.gputc( 0x12 );
	exitPlotter.gprint( "S0M10,-100A 12!" );
	exitPlotter.gputc( 0x08 );
	exitPlotter.gputc( '?' );
	exitPlotter.gputc( 0x09 );
	exitPlotter.gputc( 0x0D );
	text.gprint( "S0\rM10,-100\r" );
	text.gputc( 0x11 );
	CGP115TestAccess::setPen( text, 0, CGP115TestAccess::penY( text ) );
	text.gprint( " 12!" );
	text.gputc( 0x08 );
	text.gputc( '?' );
	text.gputc( 0x09 );
#if CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR
	text.gputc( 0x0D );
#endif
	assert( !CGP115TestAccess::graphics( exitPlotter ) );
	assert( !CGP115TestAccess::hasOrigin( exitPlotter ) );
	assert( CGP115TestAccess::penX( exitPlotter ) == CGP115TestAccess::penX( text ) );
	assert( CGP115TestAccess::penY( exitPlotter ) == CGP115TestAccess::penY( text ) );
	assert( std::memcmp( exitPlotter.bitmap.bitmap, text.bitmap.bitmap, exitPlotter.bitmap.size ) == 0 );
	assert( errors.str().empty() );

	std::ostringstream reentryOutput;
	TestPlotter reentry( reentryOutput );
	reentry.gputc( 0x12 );
	reentry.gprint( "AHi" );
	reentry.gputc( 0x12 );
	reentry.gprint( "M20,-20\r" );
	assert( CGP115TestAccess::graphics( reentry ) );
#if !CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR
	reentry.gputc( 0x0D );
#endif
	assert( CGP115TestAccess::penX( reentry ) == 20 );
	assert( CGP115TestAccess::penY( reentry ) == 20 );

	std::ostringstream lfOutput;
	TestPlotter lf( lfOutput );
	lf.gputc( 0x12 );
	lf.gprint( "A\n" );
	assert( !CGP115TestAccess::graphics( lf ) );
	assert( CGP115TestAccess::penY( lf ) == ( CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR ? 24 : 0 ) );
	assert( errors.str().empty() );
}

void testMultipleColumns()
{
	for ( int count = 3; count <= 4; ++count )
	{
		std::ostringstream output;
		CGP115 plotter( ConstructorOutput( output ), 8400, 3552, 240, 80, 72, false, count );
		plotter.setSize( 1 );
		assert( CGP115TestAccess::columnCount( plotter ) == count );
		plotter.gprint( "!" );

		for ( int column = 1; column < count; ++column )
		{
			plotter.gputc( 0x0C );
			assert( CGP115TestAccess::column( plotter ) == column );
			plotter.gprint( "!" );
		}

		plotter.gputc( 0x0C );
		assert( plotter.pages == 1 );
		assert( CGP115TestAccess::column( plotter ) == 0 );
	}
}

int main()
{
	std::ostringstream errors;
	std::streambuf *oldErrors = std::cerr.rdbuf( errors.rdbuf() );
	{
		testTwoColumns();
		testMultipleColumns();
		testGraphicsOrigin();
		testGraphicsPosition();
		assert( errors.str().empty() );
		testGraphicsColor( errors );
		testGraphicsDraw( errors );
		testGraphicsRelativeDraw( errors );
		testGraphicsMove( errors );
		testGraphicsText( errors );
		testGraphicsLineStyle( errors );
		testGraphicsAxis( errors );
		testGraphicsWhitespace( errors );
		testGraphicsCommandChaining( errors );
		std::ostringstream output;
		TestPlotter plotter( output );
		plotter.gputc( 0x12 );
		plotter.gputc( 0x08 );
		plotter.gputc( 0x0D );
		assert( errors.str().empty() );

		plotter.gputc( 0x20 );
		plotter.gputc( 0x7F );
		plotter.gputc( 'X' );
		plotter.gputc( 0x08 );
		plotter.gputc( 0x1F );
		plotter.gputc( 0x80 );
		assert( errors.str().find( "Graphics command not implemented" ) == std::string::npos );
		plotter.gputc( 0x0D );
		assert( errors.str().find( "Graphics command not implemented: \"\x7f\" 7f\n" ) != std::string::npos );
		assert( errors.str().find( "Ignored in Graphics mode: 0x1f" ) != std::string::npos );
		assert( errors.str().find( "Ignored in Graphics mode: 0x80" ) != std::string::npos );

		errors.str( "" );
		{
			std::ostringstream coverageOutput;
			TestPlotter coverage( coverageOutput );
			coverage.gputc( 0x12 );
			coverage.gputc( 'P' );
			for ( int ch = 0x20; ch <= 0x7F; ++ch )
				coverage.gputc( byte( ch ) );
			coverage.gputc( 0x0D );
			assert( CGP115TestAccess::penX( coverage ) == 96 * 12 );
			assert( errors.str().empty() );
		}

		errors.str( "" );
		plotter.gputc( 'X' );
		plotter.gputc( 0x0D );
		plotter.gputc( 'B' );
		plotter.gputc( 0x0D );
		assert( errors.str() == "Invalid graphics axis command: \"X\" 58\nGraphics command not implemented: \"B\" 42\n" );
		assert( plotter.pages == 0 );

		errors.str( "" );
		plotter.gputc( 'Z' );
		plotter.gputc( 'B' );
		plotter.gputc( 0x0D );
		plotter.gputc( 'a' );
		plotter.gputc( 0x0D );
		assert( errors.str() == "Graphics command not implemented: \"Z\" 5a\nGraphics command not implemented: \"B\" 42\nGraphics command not implemented: \"a\" 61\n" );
		assert( CGP115TestAccess::graphics( plotter ) );
		assert( CGP115TestAccess::hasOrigin( plotter ) );

		errors.str( "" );
		plotter.gputc( 'C' );
		plotter.gputc( 0x11 );
		plotter.gputc( 0x12 );
		plotter.gputc( 'D' );
		plotter.gputc( 0x0D );
#if CGP115_DISCARD_GRAPHICS_COMMAND_ON_EXIT
		assert( errors.str() == "Invalid graphics draw command: \"D\" 44\n" );
#else
		assert( errors.str() == "Invalid graphics color command: \"C\" 43\nInvalid graphics draw command: \"D\" 44\n" );
#endif

		errors.str( "" );
		std::ostringstream otherOutput;
		TestPlotter other( otherOutput );
		plotter.gputc( 'E' );
		other.gputc( 0x12 );
		other.gputc( 'F' );
		other.gputc( 0x0D );
		plotter.gputc( 0x0D );
		assert( errors.str() == "Graphics command not implemented: \"F\" 46\nGraphics command not implemented: \"E\" 45\n" );

		plotter.gputc( 0x11 );
		plotter.gputc( '!' );
		std::ostringstream referenceOutput;
		TestPlotter reference( referenceOutput );
		reference.gputc( '!' );
		bool drawn = false;
		for ( size_t i = 0; i < plotter.bitmap.size; ++i )
		{
			assert( plotter.bitmap.bitmap[i] == reference.bitmap.bitmap[i] );
			if ( plotter.bitmap.bitmap[i] )
				drawn = true;
		}
		assert( drawn );
	}
	std::cerr.rdbuf( oldErrors );
}
