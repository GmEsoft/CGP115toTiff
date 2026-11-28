#pragma once

#include "TiffWriter.h"

//#define FONT_INCLUDE_DEFINITION

#include "CGP115_Font.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

// Set to 0 to retain an unfinished command when leaving graphics mode.
#ifndef CGP115_DISCARD_GRAPHICS_COMMAND_ON_EXIT
#define CGP115_DISCARD_GRAPHICS_COMMAND_ON_EXIT 1
#endif

// 0: restart each segment; 1: continue within a command; 2: continue across commands.
#ifndef CGP115_DASH_PHASE_MODE
#define CGP115_DASH_PHASE_MODE 2
#endif
#if CGP115_DASH_PHASE_MODE < 0 || CGP115_DASH_PHASE_MODE > 2
#error CGP115_DASH_PHASE_MODE must be 0, 1, or 2
#endif

// Set to 1 to process the terminating CR or LF in text mode after an A command.
#ifndef CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR
#define CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR 1
#endif
#if CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR != 0 && CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR != 1
#error CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR must be 0 or 1
#endif


class CGP115
{
public:
	Bitmap bitmap;	 // bitmap representing the page content
	TiffWriter tiff; // TIFF writer for the bitmap

	CGP115( ostream &ostr, // output stream for the TIFF writer
		int p_width,	   // width of the bitmap in units
		int p_height,	   // height of the bitmap in units
		int p_unit,		   // unit size (e.g., 254 for 1/254 inch)
		int p_cols,		   // number of columns per page
		int p_lines,	   // number of lines
		bool p_twoColumns = false,
		int p_columnCount = 1
		)
		: bitmap(
			  p_width,	// width of the bitmap in units
			  p_height, // height of the bitmap in units
			  p_unit,	// unit size (e.g., 254 for 1/254 inch)
			  6,		// p_dpch: dots per character horizontally
			  12,		// p_dpcv: dots per character vertically
			  10,		// p_cpih: characters per inch horizontally
			  5			// p_cpiv: characters per inch vertically
			  ),
		  tiff( bitmap, ostr ),						 // initialize the TIFF writer with the bitmap and output stream
		  pendingGraphicsInput_( GraphicsCommands ), // pending graphics input state
		  graphicsOriginX_( 0 ),					 // X coordinate of the graphics origin
		  graphicsOriginY_( 0 ),					 // Y coordinate of the graphics origin
		  hasGraphicsOrigin_( false ),				 // whether the graphics origin is set
		  printDirection_( 0 ),						 // print direction
		  lineStyle_( 0 ),							 // line style for graphics
		  dashPhase_( 0 ),							 // dash phase for graphics
		  dirty_( false ),							 // whether the bitmap has been modified
		  penColor_( 0 )							 // current pen color for graphics
	{
		cerr << "Initializing CGP115 with width=" << p_width << ", height=" << p_height << ", unit=" << p_unit << ", cols=" << p_cols << ", lines=" << p_lines << endl;
		cols = p_cols;	 // number of columns per page
		lines = p_lines; // number of lines per page

		size = 2; // default character size: 1 for 80 characters per line, 2 for 40 characters per line

		xsize = bitmap.ppdh;		 // pixels per dot horizontally
		xsizeden = 1;				 // pixels per dot horizontally denominator
		xsizenum = xsize * xsizeden; // pixels per dot horizontally numerator

		ysize = bitmap.ppdv;		 // pixels per dot vertically
		ysizeden = 1;				 // pixels per dot vertically denominator
		ysizenum = ysize * ysizeden; // pixels per dot vertically numerator

		xpitch = 6;	 // dots per char
		ypitch = 12; // dots per line 12/72"

		xposmax = cols * xpitch;  // 80 chars width for size = 1
		yposmax = lines * ypitch; // 125 lines height for size = 1

		xmargin = ( bitmap.width - xposmax * bitmap.ppdh ) / 2;	 // horizontal margin
		ymargin = ( bitmap.height - yposmax * bitmap.ppdv ) / 2; // vertical margin
		columnCount_ = p_twoColumns ? 2 : p_columnCount;
		if ( columnCount_ < 1 )
			columnCount_ = 1;
		if ( columnCount_ > 4 )
			throw invalid_argument( "Unsupported column count" );
		column_ = 0;
		pageXmargin_ = xmargin;
		columnStride_ = 0;
		if ( columnCount_ > 1 )
		{
			const int columnWidth = xposmax * bitmap.ppdh;
			const int remaining = bitmap.width - columnCount_ * columnWidth;
			if ( remaining < columnCount_ + 1 )
				throw invalid_argument( "Page is too narrow for the requested printable columns and margins" );
			pageXmargin_ = remaining / ( columnCount_ + 1 );
			columnStride_ = columnWidth + pageXmargin_;
			xmargin = pageXmargin_;
		}

		xposmin = 0; // minimum x position
		yposmin = 0; // minimum y position

		toplines = 0;  // number of top lines to skip
		skiplines = 0; // number of lines to skip after top lines

		cr_crlf = true;	  // whether to convert CR to CRLF
		lf_crlf = false;  // whether to convert LF to CRLF
		graphics = false; // whether currently in graphics mode
		weight = 1;		  // pen weight

		positioning = 0; // positioning mode
		pages = 0;		 // number of pages printed

		home(); // move to home position
	}

	~CGP115()
	{
		eject();
	}

	void home()
	{
		x = 0;
		xpos = xposmin;
		ypos = yposmin + toplines * ypitch;
	}

	void gputc( byte ch )
	{
		byte ch7 = graphics ? ch : ch & 0x7F;

		if ( graphics && pendingGraphicsInput_ == GraphicsTextAfterExit && ch != 0x0D && ch != 0x0A )
		{
			graphicsCommand_ += char( ch );
			return;
		}

		if ( ch == 0x12 ) // Start graphics mode
		{
			if ( !hasGraphicsOrigin_ )
			{
				graphicsOriginX_ = xposmin;
				graphicsOriginY_ = ypos;
				hasGraphicsOrigin_ = true;
			}
			graphics = true;
		}
		else if ( ch == 0x11 ) // End graphics mode
		{
#if CGP115_DISCARD_GRAPHICS_COMMAND_ON_EXIT
			graphicsCommand_.clear();
			pendingGraphicsInput_ = GraphicsCommands;
#endif
			graphics = false;
		}
		else if ( graphics )
		{
			if ( ch >= 0x20 && ch <= 0x7F )
			{
				graphicsCommand_ += char( ch );
				if ( pendingGraphicsInput_ == GraphicsCommands && ch == 'A' )
					pendingGraphicsInput_ = GraphicsTextAfterExit;
				else if ( pendingGraphicsInput_ == GraphicsCommands && ch == 'P' )
					pendingGraphicsInput_ = GraphicsPrint;
			}
			else if ( ch == 0x08 )
			{
				if ( !graphicsCommand_.empty() )
				{
					graphicsCommand_.erase( graphicsCommand_.size() - 1 );
					if ( pendingGraphicsInput_ == GraphicsPrint && graphicsCommand_.find( 'P' ) == string::npos )
						pendingGraphicsInput_ = GraphicsCommands;
				}
			}
			else if ( ch == 0x0D || ch == 0x0A ) // Carriage Return or Line Feed
			{
				processGraphicsLine( ch );
			}
			else if ( ch != 0x09 )
			{
				if ( pendingGraphicsInput_ != GraphicsPrint )
					cerr << "Ignored in Graphics mode: 0x" << hex << setw( 2 ) << setfill( '0' ) << short( ch ) << endl;
			}
		}
		else if ( ch == 0x08 ) // Backspace
		{
			// Move cursor back one position
			--x;
			xpos -= xpitch;
		}
		else if ( ch == 0x09 ) // Horizontal tab (extension)
		{
			while ( x % 7 )
				gputc( ' ' );
		}
		else if ( ch == 0x0A ) // Line Feed
		{
			lf();
			if ( lf_crlf )
			{
				xpos = xposmin;
				x = 0;
			}
		}
		else if ( ch == 0x0B ) // Reverse Line Feed
		{
			rlf();
			if ( lf_crlf )
			{
				xpos = xposmin;
				x = 0;
			}
		}
		else if ( ch == 0x0C ) // Form Feed (extension)
		{
			advanceColumn();
		}
		else if ( ch == 0x0D ) // Carriage Return
		{
			xpos = xposmin;
			x = 0;
			if ( cr_crlf )
			{
				lf();
			}
		}
		else if ( ch == 0x1D ) // Rotate pen holder
		{
			// Rotate pen holder command
			rotatePens();
		}
		else if ( ch >= 0x20 ) // Printable text character
		{
			int xpos0 = xpos;
			int ypos0 = ypos;
			if ( ch - 0x20 < sizeof( CGP115_Font ) / sizeof( CGP115_Font[0] ) )
			{
				const char *glyph = CGP115_Font[ch - 0x20];
				int pen_down = 0;
				for ( const char *p = glyph; *p; ++p )
				{
					char c = *p;
					// Process the pen movement commands here
					if ( c == '+' )
					{
						// Pen down
						pen_down = 1;
					}
					else if ( c == '-' )
					{
						// Pen up
						pen_down = 0;
					}
					else if ( c >= '0' && c <= '7' )
					{
						// Move pen in direction c - '0'
						int dx, dy;
						glyphStep( c, size, 0, dx, dy );
						int x = xpos + dx;
						int y = ypos + dy;

						if ( pen_down )
						{
							int n = 4 * size;
							for ( int k = 0; k <= n; ++k )
							{
								int px = ( xpos * n + ( x - xpos ) * k ) * xsizenum / n / xsizeden + xmargin;
								int py = ( ypos * n + ( y - ypos ) * k ) * ysizenum / n / ysizeden + ymargin;
								int width = xsize * weight;
								if ( columnCount_ > 1 )
								{
									int right = xmargin + xposmax * xsizenum / xsizeden;
									width = min( px + width, right ) - max( px, xmargin );
									px = max( px, xmargin );
								}
								if ( width > 0 )
									bitmap.set( px, py, width, ysize * weight );
							}
						}
						xpos = x;
						ypos = y;
					}
				}
			}
			xpos = xpos0;
			ypos = ypos0;

			xpos += xpitch * size;
			++x;
			dirty_ = true;

			if ( xpos >= xposmax )
			{
				xpos = xposmin;
				x = 0;
				lf();
			}
		}
		else
		{
			cerr << "Ignored in Text mode: 0x" << hex << setw( 2 ) << setfill( '0' ) << short( ch ) << endl;
		}
	}

	void lf()
	{
		ypos += ypitch * size;
		if ( ypos >= yposmax )
		{
			advanceColumn();
			ypos = yposmin; // LF should not advance by toplines
		}
		else if ( ypos >= yposmax - ypitch * ( skiplines - toplines ) )
		{
			advanceColumn(); // advance by toplines
		}
	}

	void rlf() // Reverse Line Feed
	{
		ypos -= ypitch * size;
		if ( ypos < yposmin )
		{
			advanceColumn();
			ypos = yposmin; // RLF should not retreat by toplines
		}
		else if ( ypos < yposmin + ypitch * ( skiplines - toplines ) )
		{
			advanceColumn(); // retreat by toplines
		}
	}

	void gprint( const char *p )
	{
		for ( ; *p; ++p )
			gputc( *p );
	}

	void eject()
	{
		if ( dirty_ )
		{
			++pages;
			tiff.print();
			bitmap.clear();
			if ( columnCount_ == 1 )
				home();
		}
		dirty_ = false;
		if ( columnCount_ > 1 )
		{
			column_ = 0;
			xmargin = pageXmargin_;
			home();
		}
	}

	void setTopLines( int p_toplines )
	{
		toplines = p_toplines;
		while ( ypos < toplines * ypitch )
			lf();
	}

	void setSkipLines( int p_skiplines )
	{
		skiplines = p_skiplines;
		// cerr << "SkipLines: " << skiplines << endl;
	}

	void setCrLf( bool p_cr_crlf, bool p_lf_crlf )
	{
		cr_crlf = p_cr_crlf;
		lf_crlf = p_lf_crlf;
	}

	// Pen codes: 0 black, 1 blue, 2 green, 3 red.
	void setColor( int p_color )
	{
		switch ( p_color )
		{
		case 0:
			bitmap.setColor( Bitmap::Black );
			break;
		case 1:
			bitmap.setColor( Bitmap::Blue );
			break;
		case 2:
			bitmap.setColor( Bitmap::Green );
			break;
		case 3:
			bitmap.setColor( Bitmap::Red );
			break;
		default:
			cerr << "Unsupported pen color: " << p_color << endl;
			return;
		}
		penColor_ = p_color;
	}

	void rotatePens()
	{
		setColor( ( penColor_ + 1 ) % 4 );
	}

	void setWeight( int p_weight )
	{
		weight = p_weight;
	}

	void setSize( int p_size )
	{
		size = p_size;
	}

	int pages;

private:
	friend struct CGP115TestAccess;

	void advanceColumn()
	{
		if ( columnCount_ > 1 && column_ + 1 < columnCount_ )
		{
			++column_;
			xmargin = pageXmargin_ + column_ * columnStride_;
			home();
		}
		else
			eject();
	}

	enum PendingGraphicsInput
	{
		GraphicsCommands,
		GraphicsPrint,
		GraphicsTextAfterExit
	};

	// Determine if a character is a valid graphics command letter
	// Parameters:
	//   ch - character to check
	// Returns true if the character is a valid graphics command letter, false otherwise
	static bool isGraphicsCommandLetter( char ch )
	{
		return ( ch >= 'A' && ch <= 'Z' ) || ( ch >= 'a' && ch <= 'z' );
	}

	// Process a line of graphics commands
	// Parameters:
	//   terminator - character that terminates the graphics command line
	void processGraphicsLine( byte terminator )
	{
		string line;
		line.swap( graphicsCommand_ );
		pendingGraphicsInput_ = GraphicsCommands;
		size_t pos = 0;
		while ( pos < line.size() )
		{
			while ( pos < line.size() && line[pos] == ' ' )
				++pos;
			if ( pos == line.size() )
				break;
			const size_t start = pos++;
			if ( line[start] == 'A' )
			{
				graphicsCommand_ = "A";
				executeGraphicsCommand();
				graphicsCommand_.clear();
				for ( ; pos < line.size(); ++pos )
					gputc( byte( line[pos] ) );
#if CGP115_GRAPHICS_EXIT_REPLAY_TERMINATOR
				gputc( terminator );
#endif
				return;
			}
			if ( line[start] == 'P' )
				pos = line.size();
			else
				while ( pos < line.size() && !isGraphicsCommandLetter( line[pos] ) )
					++pos;
			graphicsCommand_.assign( line, start, pos - start );
			executeGraphicsCommand();
			graphicsCommand_.clear();
		}
	}

	// Compute the step for a glyph based on its code, character size, and direction
	// Parameters:
	//   code - character code representing the glyph
	//   charSize - size of the character
	//   direction - direction of the glyph (0-3)
	//   dx - output parameter for the x step
	//   dy - output parameter for the y step
	static void glyphStep( char code, int charSize, int direction, int &dx, int &dy )
	{
		static const int stepsX[] = { 0, 1, 1, 1, 0, -1, -1, -1 };
		static const int stepsY[] = { -1, -1, 0, 1, 1, 1, 0, -1 };
		const int x = stepsX[code - '0'] * charSize;
		const int y = stepsY[code - '0'] * charSize;
		switch ( direction )
		{
		case 1:
			dx = -y;
			dy = x;
			break;
		case 2:
			dx = -x;
			dy = -y;
			break;
		case 3:
			dx = y;
			dy = -x;
			break;
		default:
			dx = x;
			dy = y;
			break;
		}
	}

	// Parse a graphics coordinate from the current graphics command
	// Returns true if a valid coordinate was parsed, false otherwise
	// Parameters:
	//   pos - current position in the graphics command string
	//   value - output parameter to store the parsed coordinate value
	bool parseGraphicsCoordinate( size_t &pos, int &value )
	{
		bool negative = false;
		if ( pos < graphicsCommand_.size() && ( graphicsCommand_[pos] == '+' || graphicsCommand_[pos] == '-' ) )
		{
			negative = graphicsCommand_[pos] == '-';
			++pos;
		}
		if ( pos == graphicsCommand_.size() || graphicsCommand_[pos] < '0' || graphicsCommand_[pos] > '9' )
			return false;

		value = 0;
		while ( pos < graphicsCommand_.size() && graphicsCommand_[pos] >= '0' && graphicsCommand_[pos] <= '9' )
		{
			value = value * 10 + graphicsCommand_[pos++] - '0';
			if ( value > 999 )
				return false;
		}
		if ( negative )
			value = -value;
		return true;
	}

	// Clip a graphics edge against the clipping boundaries
	// Parameters:
	//   p - edge parameter
	//   q - edge parameter
	//   first - reference to the first intersection parameter
	//   last - reference to the last intersection parameter
	// Returns true if the edge is within the clipping boundaries, false otherwise
	static bool clipGraphicsEdge( double p, double q, double &first, double &last )
	{
		if ( p == 0 )
			return q >= 0;
		double t = q / p;
		if ( p < 0 )
		{
			if ( t > last )
				return false;
			if ( t > first )
				first = t;
		}
		else
		{
			if ( t < first )
				return false;
			if ( t < last )
				last = t;
		}
		return true;
	}

	// Draw a graphics line on the bitmap
	// Parameters:
	//   startX - starting x coordinate of the line
	//   startY - starting y coordinate of the line
	//   endX - ending x coordinate of the line
	//   endY - ending y coordinate of the line
	//   lineStyle - style of the line (0 for solid, >0 for dashed)
	//   phase - phase offset for dashed lines
	// Returns true if the line was drawn, false otherwise
	bool drawGraphicsLine( int startX, int startY, int endX, int endY, int lineStyle = 0, double phase = 0 )
	{
		const double scaleX = double( xsizenum ) / xsizeden;
		const double scaleY = double( ysizenum ) / ysizeden;
		const int left = max( 0, int( ceil( xmargin + xposmin * scaleX ) ) );
		const int top = max( 0, int( ceil( ymargin + yposmin * scaleY ) ) );
		const int right = min( bitmap.width - 1, int( ceil( xmargin + xposmax * scaleX ) ) - 1 );
		const int bottom = min( bitmap.height - 1, int( ceil( ymargin + yposmax * scaleY ) ) - 1 );
		if ( left > right || top > bottom )
			return false;

		const double pixelStartX = xmargin + startX * scaleX;
		const double pixelStartY = ymargin + startY * scaleY;
		const double dx = ( double( endX ) - startX ) * scaleX;
		const double dy = ( double( endY ) - startY ) * scaleY;
		double first = 0, last = 1;
		if ( !clipGraphicsEdge( -dx, pixelStartX - left, first, last ) || !clipGraphicsEdge( dx, right - pixelStartX, first, last ) || !clipGraphicsEdge( -dy, pixelStartY - top, first, last ) || !clipGraphicsEdge( dy, bottom - pixelStartY, first, last ) )
			return false;

		int px = int( floor( pixelStartX + first * dx + 0.5 ) );
		int py = int( floor( pixelStartY + first * dy + 0.5 ) );
		const int targetX = int( floor( pixelStartX + last * dx + 0.5 ) );
		const int targetY = int( floor( pixelStartY + last * dy + 0.5 ) );
		const long long deltaX = static_cast<long long>( targetX ) - px;
		const long long deltaY = static_cast<long long>( targetY ) - py;
		const long long stepX = deltaX < 0 ? -deltaX : deltaX;
		const long long stepY = deltaY < 0 ? -deltaY : deltaY;
		const int directionX = px < targetX ? 1 : -1;
		const int directionY = py < targetY ? 1 : -1;
		long long error = stepX - stepY;
		const double logicalDx = double( endX ) - startX;
		const double logicalDy = double( endY ) - startY;
		const double length = sqrt( logicalDx * logicalDx + logicalDy * logicalDy );
		const int dashLength = lineStyle + 1;
		bool drawn = false;
		for ( ;; )
		{
			const int width = min( xsize * weight, right - px + 1 );
			const int height = min( ysize * weight, bottom - py + 1 );
			if ( lineStyle == 0 )
			{
				bitmap.set( px, py, width, height );
				drawn = true;
			}
			else
			{
				for ( int i = 0; i < width; ++i )
					for ( int j = 0; j < height; ++j )
					{
						double along = 0;
						if ( length > 0 )
						{
							along = ( ( px + i - pixelStartX ) / scaleX * logicalDx + ( py + j - pixelStartY ) / scaleY * logicalDy ) / length;
							if ( along < 0 || along > length )
								continue;
						}
						if ( fmod( phase + along, 2 * dashLength ) < dashLength )
						{
							bitmap.set( px + i, py + j );
							drawn = true;
						}
					}
			}
			if ( px == targetX && py == targetY )
				break;
			const long long twiceError = 2 * error;
			if ( twiceError > -stepY )
			{
				error -= stepY;
				px += directionX;
			}
			if ( twiceError < stepX )
			{
				error += stepX;
				py += directionY;
			}
		}
		return drawn;
	}

	// Execute a graphics movement command
	// Parameters:
	//   relative - true if the movement is relative, false if absolute
	//   draw - true to draw a line to the destination, false to just move the cursor
	// Returns true if the command was successfully executed, false otherwise
	bool executeGraphicsMovement( bool relative, bool draw )
	{
		size_t pos = 1;
		double phase = CGP115_DASH_PHASE_MODE == 2 ? dashPhase_ : 0;
		for ( ;; )
		{
			int relativeX, relativeY;
			if ( !parseGraphicsCoordinate( pos, relativeX ) || pos == graphicsCommand_.size() || graphicsCommand_[pos++] != ',' || !parseGraphicsCoordinate( pos, relativeY ) || ( pos < graphicsCommand_.size() && graphicsCommand_[pos] != ',' ) )
				return false;

			// Graphics Y increases upwards; bitmap and pen Y increase downwards.
			const long long destinationX = static_cast<long long>( relative ? xpos : graphicsOriginX_ ) + relativeX;
			const long long destinationY = static_cast<long long>( relative ? ypos : graphicsOriginY_ ) - relativeY;
			if ( destinationX < numeric_limits<int>::min() || destinationX > numeric_limits<int>::max() || destinationY < numeric_limits<int>::min() || destinationY > numeric_limits<int>::max() )
				return false;
			const int endX = int( destinationX );
			const int endY = int( destinationY );
			if ( draw )
			{
				if ( drawGraphicsLine( xpos, ypos, endX, endY, lineStyle_, phase ) )
					dirty_ = true;
				if ( lineStyle_ != 0 && CGP115_DASH_PHASE_MODE != 0 )
				{
					const double dx = double( endX ) - xpos;
					const double dy = double( endY ) - ypos;
					phase = fmod( phase + sqrt( dx * dx + dy * dy ), 2 * ( lineStyle_ + 1 ) );
					if ( CGP115_DASH_PHASE_MODE == 2 )
						dashPhase_ = phase;
				}
			}
			xpos = endX;
			ypos = endY;
			x = ( xpos - xposmin ) / ( xpitch * size );
			if ( pos == graphicsCommand_.size() )
				return true;
			++pos;
		}
	}

	// Check if a value is within the valid pen coordinate range
	// Parameters:
	//   value - the value to check
	// Returns true if the value is within the range of valid pen coordinates, false otherwise
	static bool isPenCoordinate( long long value )
	{
		return value >= numeric_limits<int>::min() && value <= numeric_limits<int>::max();
	}

	// Execute a graphics axis command
	// Parameters:
	//   None (uses the current graphics command string)
	// Returns true if the command was successfully executed, false otherwise
	bool executeGraphicsAxis()
	{
		size_t pos = 1;
		int axis, step, interval;
		if ( !parseGraphicsCoordinate( pos, axis ) || pos == graphicsCommand_.size() || graphicsCommand_[pos++] != ',' || !parseGraphicsCoordinate( pos, step ) || pos == graphicsCommand_.size() || graphicsCommand_[pos++] != ',' || !parseGraphicsCoordinate( pos, interval ) || pos != graphicsCommand_.size() || ( axis != 0 && axis != 1 ) || step == 0 || interval < 1 || interval > 255 )
			return false;

		const long long distance = static_cast<long long>( step ) * interval;
		const long long endX = static_cast<long long>( xpos ) + ( axis == 1 ? distance : 0 );
		const long long endY = static_cast<long long>( ypos ) - ( axis == 0 ? distance : 0 );
		const long long cross = axis == 1 ? ypos : xpos;
		if ( !isPenCoordinate( endX ) || !isPenCoordinate( endY ) )
			return false;
		const int tickMin = int( max( cross - 2, static_cast<long long>( numeric_limits<int>::min() ) ) );
		const int tickMax = int( min( cross + 2, static_cast<long long>( numeric_limits<int>::max() ) ) );

		if ( drawGraphicsLine( xpos, ypos, int( endX ), int( endY ) ) )
			dirty_ = true;
		for ( int i = 0; i <= interval; ++i )
		{
			const long long offset = static_cast<long long>( step ) * i;
			const int tickX = int( static_cast<long long>( xpos ) + ( axis == 1 ? offset : 0 ) );
			const int tickY = int( static_cast<long long>( ypos ) - ( axis == 0 ? offset : 0 ) );
			const bool drawn = axis == 1
								   ? drawGraphicsLine( tickX, tickMin, tickX, tickMax )
								   : drawGraphicsLine( tickMin, tickY, tickMax, tickY );
			if ( drawn )
				dirty_ = true;
		}
		xpos = int( endX );
		ypos = int( endY );
		x = ( xpos - xposmin ) / ( xpitch * size );
		return true;
	}

	// Print a graphics character at the current pen position
	// Parameters:
	//   ch - the character to print
	// Returns true if the character was successfully printed, false otherwise
	bool printGraphicsCharacter( byte ch )
	{
		const int advance = xpitch * size;
		const long long nextX = static_cast<long long>( xpos ) + ( printDirection_ == 0 ? advance : printDirection_ == 2 ? -advance
																														 : 0 );
		const long long nextY = static_cast<long long>( ypos ) + ( printDirection_ == 1 ? advance : printDirection_ == 3 ? -advance
																														 : 0 );
		if ( !isPenCoordinate( nextX ) || !isPenCoordinate( nextY ) )
			return false;

		const char *glyph = CGP115_Font[ch - 0x20];
		for ( int pass = 0; pass < 2; ++pass )
		{
			long long penX = xpos, penY = ypos;
			bool penDown = false;
			for ( const char *p = glyph; *p; ++p )
			{
				if ( *p == '+' )
					penDown = true;
				else if ( *p == '-' )
					penDown = false;
				else if ( *p >= '0' && *p <= '7' )
				{
					int dx, dy;
					glyphStep( *p, size, printDirection_, dx, dy );
					const long long newX = penX + dx;
					const long long newY = penY + dy;
					if ( !isPenCoordinate( newX ) || !isPenCoordinate( newY ) )
						return false;
					if ( pass == 1 && penDown && drawGraphicsLine( int( penX ), int( penY ), int( newX ), int( newY ) ) )
						dirty_ = true;
					penX = newX;
					penY = newY;
				}
			}
		}
		xpos = int( nextX );
		ypos = int( nextY );
		x = ( xpos - xposmin ) / ( xpitch * size );
		return true;
	}

	// Execute the current graphics command stored in graphicsCommand_
	// Parameters: None
	// Returns: None
	void executeGraphicsCommand()
	{
		const size_t first = graphicsCommand_.find_first_not_of( ' ' );
		if ( first == string::npos )
			return;
		if ( graphicsCommand_[first] == 'P' )
			graphicsCommand_.erase( 0, first );
		else
			graphicsCommand_.erase( remove( graphicsCommand_.begin(), graphicsCommand_.end(), ' ' ), graphicsCommand_.end() );

		switch ( graphicsCommand_[0] )
		{
		case 'A': // Abort graphics mode and return to the left margin
			graphics = false;
			hasGraphicsOrigin_ = false;
			graphicsOriginX_ = 0;
			graphicsOriginY_ = 0;
			xpos = xposmin;
			x = 0;
			return;
		case 'C': // Set color
			if ( graphicsCommand_.size() == 2 && graphicsCommand_[1] >= '0' && graphicsCommand_[1] <= '3' )
			{
				setColor( graphicsCommand_[1] - '0' );
				return;
			}
			break;
		case 'D': // Draw graphics line (absolute)
		case 'J': // Draw graphics line (relative)
			if ( executeGraphicsMovement( graphicsCommand_[0] == 'J', true ) )
				return;
			break;
		case 'H': // Move graphics cursor to home position (origin)
			xpos = graphicsOriginX_;
			ypos = graphicsOriginY_;
			x = ( xpos - xposmin ) / ( xpitch * size );
			return;
		case 'I': // Set graphics origin
			graphicsOriginX_ = xpos;
			graphicsOriginY_ = ypos;
			hasGraphicsOrigin_ = true;
			return;
		case 'L': // Set line style
		{
			size_t pos = 1;
			int n;
			if ( parseGraphicsCoordinate( pos, n ) && pos == graphicsCommand_.size() && n >= 0 && n <= 15 )
			{
				lineStyle_ = n;
				dashPhase_ = 0;
				return;
			}
			break;
		}
		case 'M': // Move graphics cursor to absolute position
		case 'R': // Move graphics cursor to relative position
			if ( executeGraphicsMovement( graphicsCommand_[0] == 'R', false ) )
				return;
			break;
		case 'P': // Print text in graphics mode
			for ( size_t pos = 1; pos < graphicsCommand_.size(); ++pos )
				if ( !printGraphicsCharacter( byte( graphicsCommand_[pos] ) ) )
				{
					cerr << "Graphics print position out of range" << endl;
					return;
				}
			return;
		case 'Q': // Set print direction
			if ( graphicsCommand_.size() == 2 && graphicsCommand_[1] >= '0' && graphicsCommand_[1] <= '3' )
			{
				printDirection_ = graphicsCommand_[1] - '0';
				return;
			}
			break;
		case 'S': // Set character size
		{
			size_t pos = 1;
			int n = 0;
			if ( ( pos == graphicsCommand_.size() || parseGraphicsCoordinate( pos, n ) ) && pos == graphicsCommand_.size() && n >= 0 && n <= 63 )
			{
				size = n + 1;
				x = ( xpos - xposmin ) / ( xpitch * size );
				return;
			}
			break;
		}
		case 'X': // Draw graphics axis
			if ( executeGraphicsAxis() )
				return;
			break;
		default:
			break;
		}

		ostringstream message;
		message << ( graphicsCommand_[0] == 'C'									? "Invalid graphics color command:"
					 : graphicsCommand_[0] == 'D' || graphicsCommand_[0] == 'J' ? "Invalid graphics draw command:"
					 : graphicsCommand_[0] == 'M' || graphicsCommand_[0] == 'R' ? "Invalid graphics move command:"
					 : graphicsCommand_[0] == 'S'								? "Invalid graphics size command:"
					 : graphicsCommand_[0] == 'Q'								? "Invalid graphics direction command:"
					 : graphicsCommand_[0] == 'L'								? "Invalid graphics line style command:"
					 : graphicsCommand_[0] == 'X'								? "Invalid graphics axis command:"
																				: "Graphics command not implemented:" );
		message << " \"" << graphicsCommand_ << '"';
		for ( string::const_iterator it = graphicsCommand_.begin(); it != graphicsCommand_.end(); ++it )
			message << ' ' << hex << setw( 2 ) << setfill( '0' ) << int( static_cast<unsigned char>( *it ) );
		cerr << message.str() << endl;
	}

private:
	int size;  // character size (1 to 64)
	int lines; // Number of lines per page
	int cols;  // Number of columns per page

	int xsize;	  // Width of the bitmap in pixels
	int xsizenum; // Numerator for horizontal scaling
	int xsizeden; // Denominator for horizontal scaling

	int ysize;	  // Height of the bitmap in pixels
	int ysizenum; // Numerator for vertical scaling
	int ysizeden; // Denominator for vertical scaling

	int xpitch; // Horizontal pitch
	int ypitch; // Vertical pitch

	int xmargin; // Horizontal margin
	int ymargin; // Vertical margin
	int xposmin; // Minimum horizontal position
	int yposmin; // Minimum vertical position
	int xposmax; // Maximum horizontal position
	int yposmax; // Maximum vertical position

	int pageXmargin_;  // Page horizontal margin
	int columnStride_; // Column stride = width of a column including margins
	int column_;	   // Current column
	int columnCount_;  // Number of printable columns

	int xpos; // Current horizontal position
	int ypos; // Current vertical position

	int x; // current horizontal character position

	int toplines;  // Number of top lines to skip
	int skiplines; // Number of lines to skip after page eject

	int positioning; // Positioning mode

	bool cr_crlf;  // Carriage return to CRLF conversion flag
	bool lf_crlf;  // Line feed to CRLF conversion flag
	bool graphics; // Graphics mode flag

	string graphicsCommand_;					// Current graphics command
	PendingGraphicsInput pendingGraphicsInput_; // Pending graphics input

	// Origin uses the same logical coordinates as xpos and ypos.
	int graphicsOriginX_;	 // Graphics origin X coordinate
	int graphicsOriginY_;	 // Graphics origin Y coordinate
	bool hasGraphicsOrigin_; // Flag indicating if graphics origin is set
	int printDirection_;	 // Print direction
	int lineStyle_;			 // Line style
	double dashPhase_;		 // Dash phase for line style
	int weight;				 // Line weight

	bool dirty_; // Dirty flag indicating if the page has been modified
	int penColor_; // Current pen color
};
