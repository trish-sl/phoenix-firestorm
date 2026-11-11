
GBufferInfo getGBuffer(vec2 screenpos);
float getDepth(vec2 pos_screen);
vec4 getPositionWithDepth(vec2 pos_screen, float depth);

void main()
{
    vec2 tc = vary_fragcoord.xy;
    float depth = getDepth(tc);
