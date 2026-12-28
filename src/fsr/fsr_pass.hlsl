// FSR 1.0 passes: EASU (edge-adaptive upscale) into easuTex, then RCAS (sharpen) into the back buffer.
// The defines and the headers are prepended by gen_fsr_src.py.
Texture2D<float4> srcTex  : register(t0);   // 1024x768 game frame (BGRA)
Texture2D<float4> easuTex : register(t1);   // EASU output at window resolution
SamplerState samLin : register(s0);
cbuffer Cb : register(b0) {
    float4 g_in;    // in.w, in.h, in.w, in.h
    float4 g_out;   // out.w, out.h, rcas sharpness, 0
    float4 g_fit;   // window offset of the picture, 0, 0
};

AF4 FsrEasuRF(AF2 p) { return srcTex.GatherRed(samLin, p); }
AF4 FsrEasuGF(AF2 p) { return srcTex.GatherGreen(samLin, p); }
AF4 FsrEasuBF(AF2 p) { return srcTex.GatherBlue(samLin, p); }
AF4 FsrRcasLoadF(ASU2 p) { return easuTex.Load(int3(p, 0)); }
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) { }

struct VSO { float4 pos : SV_Position; };
VSO VS(uint id : SV_VertexID) {
    VSO o;
    float2 uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}
float4 PS_EASU(VSO i) : SV_Target {
    AU4 c0, c1, c2, c3;
    FsrEasuCon(c0, c1, c2, c3, g_in.x, g_in.y, g_in.z, g_in.w, g_out.x, g_out.y);
    AF3 pix;
    FsrEasuF(pix, AU2(i.pos.xy), c0, c1, c2, c3);
    return float4(pix, 1);
}
float4 PS_RCAS(VSO i) : SV_Target {
    AU4 rc;
    FsrRcasCon(rc, g_out.z);
    AU2 ip = AU2(i.pos.xy - g_fit.xy);
    AF1 r, g, b;
    FsrRcasF(r, g, b, ip, rc);
    return float4(r, g, b, 1);
}
