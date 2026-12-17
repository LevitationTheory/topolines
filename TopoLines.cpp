#include "TopoLines.h"
using namespace ffglex;

enum ParamType : FFUInt32
{
	PT_LEVELS,
	PT_THICKNESS,
	PT_SMOOTH,
	PT_DETAIL,
	PT_INDEX_EVERY,
	PT_INDEX_BOOST,
	PT_OFFSET,
	PT_ANIMATE,
	PT_HILLSHADE,
	PT_TINT,
	PT_INVERT,
	PT_PAPER_MIX,
	PT_LINE_R,
	PT_LINE_G,
	PT_LINE_B,
	PT_PAPER_R,
	PT_PAPER_G,
	PT_PAPER_B
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< TopoLines >,
	"TPLN",
	"Topo Lines",
	2, 1,
	1, 0,
	FF_EFFECT,
	"Topographic contour lines that follow the incoming image",
	"Contour lines from image luminance, like a topography map" );

static const char _vertexShaderCode[] = R"(#version 410 core
uniform vec2 MaxUV;

layout( location = 0 ) in vec4 vPosition;
layout( location = 1 ) in vec2 vUV;

out vec2 uv;

void main()
{
	gl_Position = vPosition;
	uv = vUV * MaxUV;
}
)";

static const char _fragmentShaderCode[] = R"(#version 410 core
uniform sampler2D InputTexture;
uniform vec2  MaxUV;
uniform vec2  Resolution;     // input texture content size in pixels

uniform float Levels;         // number of bands
uniform float Thickness;      // px
uniform float Smoothing;      // px
uniform float Detail;         // 0..1
uniform float IndexEvery;     // integer >= 1
uniform float IndexBoost;     // 0..1
uniform float Offset;         // elevation offset, in bands
uniform float HillShade;      // 0..1
uniform float Tint;           // 0..1
uniform float Invert;         // 0/1
uniform float PaperMix;       // 0..1
uniform vec3  LineColor;
uniform vec3  PaperColor;

in vec2 uv;
out vec4 fragColor;

const float PI = 3.14159265;

// Unpremultiplied luminance of the input at an arbitrary uv.
float elevAt( vec2 p )
{
	vec2 q = clamp( p, vec2( 0.0 ), MaxUV );
	vec4 c = texture( InputTexture, q );
	if( c.a > 0.0 ) c.rgb /= c.a;
	float l = dot( c.rgb, vec3( 0.299, 0.587, 0.114 ) );
	return mix( l, 1.0 - l, Invert );
}

// Smoothed elevation: 13-tap gaussian-ish disc, radius in pixels.
float elevSmooth( vec2 p, float radius )
{
	vec2 px = radius / Resolution * MaxUV;
	float w0 = 0.20;
	float sum = elevAt( p ) * w0;
	float wsum = w0;
	// inner ring (6) and outer ring (6) of a hexagonal disc
	for( int i = 0; i < 6; i++ )
	{
		float a = float( i ) * PI / 3.0;
		vec2 d = vec2( cos( a ), sin( a ) );
		sum += elevAt( p + d * px * 0.5 ) * 0.10;
		sum += elevAt( p + d * px * 1.0 ) * 0.05;
		wsum += 0.15;
	}
	return sum / wsum;
}

// Local contrast stretch so flat footage still produces plenty of contours.
float shape( float h, float mean )
{
	float s = 1.0 + Detail * 3.0;
	return clamp( 0.5 + ( h - mean ) * s, 0.0, 1.0 );
}

void main()
{
	vec2 pxUV = MaxUV / Resolution;               // uv size of one pixel
	float r = max( Smoothing, 0.75 );             // sample radius in px

	float hC = elevSmooth( uv, r );
	float hX1 = elevSmooth( uv + vec2( pxUV.x * r, 0.0 ), r );
	float hX0 = elevSmooth( uv - vec2( pxUV.x * r, 0.0 ), r );
	float hY1 = elevSmooth( uv + vec2( 0.0, pxUV.y * r ), r );
	float hY0 = elevSmooth( uv - vec2( 0.0, pxUV.y * r ), r );
	float mean = 0.25 * ( hX1 + hX0 + hY1 + hY0 );
	// A much wider blur for the contrast stretch reference.
	float base = elevSmooth( uv, r * 6.0 + 8.0 );

	float eC  = shape( hC,  base );
	float eX1 = shape( hX1, base );
	float eX0 = shape( hX0, base );
	float eY1 = shape( hY1, base );
	float eY0 = shape( hY0, base );

	// Elevation in band units.
	float v  = eC * Levels + Offset;
	vec2  g  = vec2( eX1 - eX0, eY1 - eY0 ) * 0.5 / r * Levels; // band change per pixel
	float gl = max( length( g ), 1e-4 );

	// Distance (in px) to nearest iso-line, resolution independent.
	float f = abs( fract( v - 0.5 ) - 0.5 );
	float distPx = f / gl;

	// Index contours: every Nth band is drawn heavier.
	float band = floor( v + 0.5 );
	float N = max( floor( IndexEvery + 0.5 ), 1.0 );
	float isIndex = ( mod( band, N ) < 0.5 ) ? 1.0 : 0.0;
	float w = Thickness * 0.5 * ( 1.0 + IndexBoost * 2.0 * isIndex );
	w = max( w, 0.25 );

	// Anti-aliased line coverage.
	float line = 1.0 - smoothstep( w - 0.75, w + 0.75, distPx );
	// Fade lines out where the gradient is so steep they would turn into solid fill.
	line *= 1.0 - smoothstep( 0.6, 1.2, gl / max( Thickness, 0.5 ) * 2.0 );
	// Flat regions: a band edge gives huge distPx so no noise lines appear there.

	vec4 src = texture( InputTexture, uv );
	vec3 srcRGB = src.a > 0.0 ? src.rgb / src.a : vec3( 0.0 );

	// Hypsometric tint: hue follows elevation, like layered map colours.
	float hq = floor( v ) / max( Levels, 1.0 );
	vec3 tintCol = 0.5 + 0.5 * cos( 6.28318 * ( vec3( 0.0, 0.33, 0.67 ) + hq * 0.8 + 0.55 ) );
	tintCol = mix( vec3( 0.80, 0.86, 0.78 ), tintCol, 0.75 );

	// Hillshade from the smoothed height field, light from the upper left.
	vec3 n = normalize( vec3( -g.x * 0.9, -g.y * 0.9, 1.0 ) );
	vec3 L = normalize( vec3( -0.6, 0.7, 0.55 ) );
	float shade = clamp( dot( n, L ), 0.0, 1.0 );
	shade = mix( 1.0, shade * 1.25, HillShade );

	// Ground: transparent (0) .. source image (0.5) .. solid paper (1).
	vec3 ground = mix( srcRGB, PaperColor, clamp( ( PaperMix - 0.5 ) * 2.0, 0.0, 1.0 ) );
	ground = mix( ground, tintCol * mix( vec3( 1.0 ), PaperColor, 0.35 ), Tint );
	ground *= shade;
	float groundA = mix( src.a, 1.0, clamp( ( PaperMix - 0.5 ) * 2.0, 0.0, 1.0 ) );
	groundA *= clamp( PaperMix * 2.0, 0.0, 1.0 );
	if( Tint > 0.0 ) groundA = max( groundA, Tint * src.a );

	// Lines are drawn in the line colour, slightly darker on index contours.
	vec3 lineCol = LineColor * mix( 1.0, 0.8, isIndex * IndexBoost );

	float outA = clamp( groundA + line * ( 1.0 - groundA ), 0.0, 1.0 );
	vec3 outRGB = ground * groundA * ( 1.0 - line ) + lineCol * line;

	// Respect the incoming alpha so cut-outs stay cut-outs.
	float aMask = ( PaperMix > 0.5 ) ? 1.0 : src.a;
	outRGB *= aMask;
	outA   *= aMask;

	// Premultiplied output.
	fragColor = vec4( clamp( outRGB, 0.0, outA ), outA );
}
)";

TopoLines::TopoLines() :
	time( 0.0 ), animPhase( 0.0 ), lastTime( -1.0 ),
	levels( 0.35f ), thickness( 0.15f ), smoothing( 0.25f ), indexEvery( 0.4f ), indexBoost( 0.5f ),
	animate( 0.5f ), offset( 0.0f ), detail( 0.4f ), hillshade( 0.0f ), hueRange( 0.0f ),
	paperMix( 0.5f ), invert( 0.0f ),
	lineR( 0.95f ), lineG( 0.55f ), lineB( 0.2f ),
	paperR( 0.93f ), paperG( 0.9f ), paperB( 0.8f )
{
	SetMinInputs( 1 );
	SetMaxInputs( 1 );

	SetParamInfof( PT_LEVELS, "Levels", FF_TYPE_STANDARD );
	SetParamInfof( PT_THICKNESS, "Thickness", FF_TYPE_STANDARD );
	SetParamInfof( PT_SMOOTH, "Smooth", FF_TYPE_STANDARD );
	SetParamInfof( PT_DETAIL, "Detail", FF_TYPE_STANDARD );
	SetParamInfof( PT_INDEX_EVERY, "Index Every", FF_TYPE_STANDARD );
	SetParamInfof( PT_INDEX_BOOST, "Index Weight", FF_TYPE_STANDARD );
	SetParamInfof( PT_OFFSET, "Offset", FF_TYPE_STANDARD );
	SetParamInfof( PT_ANIMATE, "Animate", FF_TYPE_STANDARD );
	SetParamInfof( PT_HILLSHADE, "Hillshade", FF_TYPE_STANDARD );
	SetParamInfof( PT_TINT, "Elevation Tint", FF_TYPE_STANDARD );
	SetParamInfof( PT_INVERT, "Invert", FF_TYPE_BOOLEAN );
	SetParamInfof( PT_PAPER_MIX, "Ground", FF_TYPE_STANDARD );
	SetParamInfof( PT_LINE_R, "Line Color", FF_TYPE_RED );
	SetParamInfof( PT_LINE_G, "Line Color_Green", FF_TYPE_GREEN );
	SetParamInfof( PT_LINE_B, "Line Color_Blue", FF_TYPE_BLUE );
	SetParamInfof( PT_PAPER_R, "Paper Color", FF_TYPE_RED );
	SetParamInfof( PT_PAPER_G, "Paper Color_Green", FF_TYPE_GREEN );
	SetParamInfof( PT_PAPER_B, "Paper Color_Blue", FF_TYPE_BLUE );

	FFGLLog::LogToHost( "Created Topo Lines effect" );
}
TopoLines::~TopoLines()
{
}

FFResult TopoLines::InitGL( const FFGLViewportStruct* vp )
{
	if( !shader.Compile( _vertexShaderCode, _fragmentShaderCode ) )
	{
		DeInitGL();
		return FF_FAIL;
	}
	if( !quad.Initialise() )
	{
		DeInitGL();
		return FF_FAIL;
	}
	return CFFGLPlugin::InitGL( vp );
}

FFResult TopoLines::SetTime( double t )
{
	if( lastTime >= 0.0 )
	{
		double dt = t - lastTime;
		if( dt < 0.0 || dt > 1.0 ) dt = 0.0;
		// Animate: centre is stopped, right scrolls up the terrain, left scrolls down.
		animPhase += dt * ( animate - 0.5 ) * 2.0 * 3.0;
	}
	lastTime = t;
	time = t;
	return CFFGLPlugin::SetTime( t );
}

FFResult TopoLines::ProcessOpenGL( ProcessOpenGLStruct* pGL )
{
	if( pGL->numInputTextures < 1 )
		return FF_FAIL;
	if( pGL->inputTextures[ 0 ] == NULL )
		return FF_FAIL;

	ScopedShaderBinding shaderBinding( shader.GetGLID() );
	ScopedSamplerActivation activateSampler( 0 );
	Scoped2DTextureBinding textureBinding( pGL->inputTextures[ 0 ]->Handle );

	shader.Set( "InputTexture", 0 );

	FFGLTextureStruct& tex = *pGL->inputTextures[ 0 ];
	FFGLTexCoords maxCoords = GetMaxGLTexCoords( tex );
	shader.Set( "MaxUV", maxCoords.s, maxCoords.t );
	shader.Set( "Resolution", (float)tex.HardwareWidth * maxCoords.s, (float)tex.HardwareHeight * maxCoords.t );

	// Map normalised parameters onto useful ranges.
	shader.Set( "Levels", 4.0f + levels * 56.0f );              // 4..60 bands
	shader.Set( "Thickness", 0.5f + thickness * 7.5f );         // 0.5..8 px
	shader.Set( "Smoothing", 0.75f + smoothing * 11.25f );      // 0.75..12 px
	shader.Set( "Detail", detail );
	shader.Set( "IndexEvery", 1.0f + floorf( indexEvery * 9.0f + 0.5f ) ); // 1..10
	shader.Set( "IndexBoost", indexBoost );
	shader.Set( "Offset", (float)fmod( animPhase, 4096.0 ) + offset * ( 4.0f + levels * 56.0f ) );
	shader.Set( "HillShade", hillshade );
	shader.Set( "Tint", hueRange );
	shader.Set( "Invert", invert > 0.5f ? 1.0f : 0.0f );
	shader.Set( "PaperMix", paperMix );
	glUniform3f( shader.FindUniform( "LineColor" ), lineR, lineG, lineB );
	glUniform3f( shader.FindUniform( "PaperColor" ), paperR, paperG, paperB );

	quad.Draw();
	return FF_SUCCESS;
}

FFResult TopoLines::DeInitGL()
{
	shader.FreeGLResources();
	quad.Release();
	return FF_SUCCESS;
}

FFResult TopoLines::SetFloatParameter( unsigned int i, float v )
{
	switch( i )
	{
	case PT_LEVELS: levels = v; break;
	case PT_THICKNESS: thickness = v; break;
	case PT_SMOOTH: smoothing = v; break;
	case PT_DETAIL: detail = v; break;
	case PT_INDEX_EVERY: indexEvery = v; break;
	case PT_INDEX_BOOST: indexBoost = v; break;
	case PT_OFFSET: offset = v; break;
	case PT_ANIMATE: animate = v; break;
	case PT_HILLSHADE: hillshade = v; break;
	case PT_TINT: hueRange = v; break;
	case PT_INVERT: invert = v; break;
	case PT_PAPER_MIX: paperMix = v; break;
	case PT_LINE_R: lineR = v; break;
	case PT_LINE_G: lineG = v; break;
	case PT_LINE_B: lineB = v; break;
	case PT_PAPER_R: paperR = v; break;
	case PT_PAPER_G: paperG = v; break;
	case PT_PAPER_B: paperB = v; break;
	default: return FF_FAIL;
	}
	return FF_SUCCESS;
}

float TopoLines::GetFloatParameter( unsigned int i )
{
	switch( i )
	{
	case PT_LEVELS: return levels;
	case PT_THICKNESS: return thickness;
	case PT_SMOOTH: return smoothing;
	case PT_DETAIL: return detail;
	case PT_INDEX_EVERY: return indexEvery;
	case PT_INDEX_BOOST: return indexBoost;
	case PT_OFFSET: return offset;
	case PT_ANIMATE: return animate;
	case PT_HILLSHADE: return hillshade;
	case PT_TINT: return hueRange;
	case PT_INVERT: return invert;
	case PT_PAPER_MIX: return paperMix;
	case PT_LINE_R: return lineR;
	case PT_LINE_G: return lineG;
	case PT_LINE_B: return lineB;
	case PT_PAPER_R: return paperR;
	case PT_PAPER_G: return paperG;
	case PT_PAPER_B: return paperB;
	}
	return 0.0f;
}
