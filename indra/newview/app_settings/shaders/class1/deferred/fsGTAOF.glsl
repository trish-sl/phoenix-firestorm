float getDepth(vec2 pos_screen);
bool isFarDepth(float d);
vec3 fsPositionWithDepthPersp(vec2 pos_screen, float depth); // deferredUtil.glsl: the camera's perspective inverse, seven terms
