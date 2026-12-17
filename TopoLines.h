#pragma once
#include <string>
#include <FFGLSDK.h>

class TopoLines : public CFFGLPlugin
{
public:
	TopoLines();
	~TopoLines();

	FFResult InitGL( const FFGLViewportStruct* vp ) override;
	FFResult ProcessOpenGL( ProcessOpenGLStruct* pGL ) override;
	FFResult DeInitGL() override;
	FFResult SetTime( double time ) override;

	FFResult SetFloatParameter( unsigned int dwIndex, float value ) override;
	float GetFloatParameter( unsigned int index ) override;

private:
	ffglex::FFGLShader shader;
	ffglex::FFGLScreenQuad quad;

	double time;
	double animPhase;
	double lastTime;

	float levels;      // number of elevation bands
	float thickness;   // line width (pixels)
	float smoothing;   // pre-blur radius (pixels)
	float indexEvery;  // every Nth line is an "index" contour
	float indexBoost;  // extra width of index lines
	float animate;     // scroll speed of the elevation offset
	float offset;      // manual elevation offset
	float detail;      // how much local contrast to boost before contouring
	float hillshade;   // relief shading amount
	float hueRange;    // hypsometric tint amount
	float paperMix;    // 0 = transparent, 0.5 = source image, 1 = solid paper colour
	float invert;
	float lineR, lineG, lineB;
	float paperR, paperG, paperB;
};
