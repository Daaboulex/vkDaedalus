uniform int FrameCount < source = "framecount"; >;

texture2D PictureTex : COLOR;
sampler2D Picture { Texture = PictureTex; };

texture2D KeptTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
sampler2D Kept { Texture = KeptTex; };

texture2D FirstTex { Width = 64; Height = 64; Format = RGBA8; };
sampler2D First { Texture = FirstTex; };

texture2D SecondTex { Width = 64; Height = 64; Format = RGBA8; };
sampler2D Second { Texture = SecondTex; };

texture2D ComputedTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
sampler2D Computed { Texture = ComputedTex; };
storage2D ComputedStorage { Texture = ComputedTex; };

texture2D ComputedAgainTex { Width = BUFFER_WIDTH; Height = BUFFER_HEIGHT; Format = RGBA8; };
sampler2D ComputedAgain { Texture = ComputedAgainTex; };
storage2D ComputedAgainStorage { Texture = ComputedAgainTex; };

texture2D ComputedMipsTex { Width = 64; Height = 64; Format = RGBA8; MipLevels = 4; };
sampler2D ComputedMips { Texture = ComputedMipsTex; };
storage2D ComputedMipsStorage { Texture = ComputedMipsTex; };

texture2D FromAFileTex < source = "solid.png"; > { Width = 64; Height = 64; Format = RGBA8; MipLevels = 2; };
sampler2D FromAFile { Texture = FromAFileTex; };
storage2D FromAFileStorage { Texture = FromAFileTex; };

void WholeScreenVS(uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD)
{
    uv.x = (id == 2) ? 2.0 : 0.0;
    uv.y = (id == 1) ? 2.0 : 0.0;
    pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

void LeftHalfStripVS(uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD)
{
    uv = float2(id % 2, id / 2);
    pos = float4(uv * float2(1.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

void OffTheScreenVS(uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD)
{
    uv = 0.0;
    pos = float4(-10000.0, -10000.0, 0.0, 1.0);
}

void PictureColorVS(uint id : SV_VertexID, out float4 pos : SV_Position, out nointerpolation float4 color : TEXCOORD)
{
    float2 uv;
    WholeScreenVS(id, pos, uv);
    color = tex2Dlod(Picture, float4(0.5, 0.5, 0.0, 0.0));
}

void KeptColorVS(uint id : SV_VertexID, out float4 pos : SV_Position, out nointerpolation float4 color : TEXCOORD)
{
    float2 uv;
    WholeScreenVS(id, pos, uv);
    color = tex2Dlod(Kept, float4(0.5, 0.5, 0.0, 0.0));
}

float4 PassedColorPS(float4 pos : SV_Position, nointerpolation float4 color : TEXCOORD) : SV_Target
{
    return color;
}

void PictureColorCS(uint3 id : SV_DispatchThreadID)
{
    tex2Dstore(ComputedStorage, int2(id.xy), tex2Dfetch(Picture, int2(id.xy)));
}

float4 ComputedPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2Dfetch(Computed, int2(pos.xy));
}

void ComputedColorCS(uint3 id : SV_DispatchThreadID)
{
    tex2Dstore(ComputedAgainStorage, int2(id.xy), tex2Dfetch(Computed, int2(id.xy)));
}

float4 ComputedAgainPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2Dfetch(ComputedAgain, int2(pos.xy));
}

void GreenCS(uint3 id : SV_DispatchThreadID)
{
    tex2Dstore(ComputedMipsStorage, int2(id.xy), float4(0.0, 1.0, 0.0, 1.0));
}

void GreenStripesCS(uint3 id : SV_DispatchThreadID)
{
    tex2Dstore(FromAFileStorage, int2(id.xy), float4(0.0, id.x % 2, 0.0, 1.0));
}

float4 SmallerMipOfTheFilePS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2Dlod(FromAFile, float4(0.5, 0.5, 0.0, 1.0));
}

float4 SmallestMipPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2Dlod(ComputedMips, float4(0.5, 0.5, 0.0, 3.0));
}

void DiscardRightHalf(float4 pos)
{
    if (pos.x >= BUFFER_WIDTH * 0.5)
        discard;
}

float4 RedPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(1.0, 0.0, 0.0, 1.0);
}

float4 RedLeftHalfPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    DiscardRightHalf(pos);
    return float4(1.0, 0.0, 0.0, 1.0);
}

void RedLeftHalfWithDepthPS(float4 pos : SV_Position, float2 uv : TEXCOORD, out float4 color : SV_Target, out float depth : SV_Depth)
{
    DiscardRightHalf(pos);
    color = float4(1.0, 0.0, 0.0, 1.0);
    depth = 0.0;
}

void NoColorPS(float4 pos : SV_Position, float2 uv : TEXCOORD)
{
}

float4 EachQuarterPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (uv.x >= 0.5 && uv.y >= 0.5)
        discard;
    return uv.y >= 0.5 ? float4(0.0, 0.0, 1.0, 1.0) : uv.x >= 0.5 ? float4(0.0, 1.0, 0.0, 1.0) : float4(1.0, 0.0, 0.0, 1.0);
}

float4 QuarterRedPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(0.25, 0.0, 0.0, 0.0);
}

float4 QuarterRedLeftHalfPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    DiscardRightHalf(pos);
    return float4(0.25, 0.0, 0.0, 1.0);
}

float4 QuarterRedRightHalfPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (pos.x < BUFFER_WIDTH * 0.5)
        discard;
    return float4(0.25, 0.0, 0.0, 1.0);
}

float4 QuarterGreenPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(0.0, 0.25, 0.0, 0.0);
}

float4 WhitePS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return 1.0;
}

float4 GreenAtTheStartPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    if (FrameCount > 30)
        discard;
    return float4(0.0, 1.0, 0.0, 1.0);
}

float4 PicturePS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2D(Picture, uv);
}

float4 BluePS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(0.0, 0.0, 1.0, 1.0);
}

float4 GreenOnceItsResultWasKeptPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    const float4 kept = tex2D(Kept, uv);
    return kept.a > 0.5 && kept.b < 0.25 ? float4(0.0, 1.0, 0.0, 1.0) : float4(1.0, 0.0, 0.0, 1.0);
}

float4 ShowKeptPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2D(Kept, uv);
}

void QuarterToBothPS(float4 pos : SV_Position, float2 uv : TEXCOORD, out float4 first : SV_Target0, out float4 second : SV_Target1)
{
    first = 0.25;
    second = 0.25;
}

float4 ShowBothPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return float4(tex2D(First, uv).r, tex2D(Second, uv).r, 0.0, 1.0);
}

technique LeavesHalf
{
    pass { VertexShader = WholeScreenVS; PixelShader = RedLeftHalfPS; }
}

technique DrawsNowhere
{
    pass { VertexShader = OffTheScreenVS; PixelShader = RedPS; }
}

technique AddsThenMasks
{
    pass { VertexShader = WholeScreenVS; PixelShader = QuarterRedPS; BlendEnable = true; SrcBlend = ONE; DestBlend = ONE; }
    pass { VertexShader = WholeScreenVS; PixelShader = WhitePS; RenderTargetWriteMask = 2; }
}

technique ThreeScreenPasses
{
    pass { VertexShader = WholeScreenVS; PixelShader = RedLeftHalfPS; }
    pass { VertexShader = WholeScreenVS; PixelShader = QuarterGreenPS; BlendEnable = true; SrcBlend = ONE; DestBlend = ONE; }
    pass { VertexShader = OffTheScreenVS; PixelShader = RedPS; }
}

technique ClearsFirst
{
    pass { VertexShader = WholeScreenVS; PixelShader = RedLeftHalfPS; ClearRenderTargets = true; }
}

technique DrawsWhereMarked
{
    pass { VertexShader = WholeScreenVS; PixelShader = RedLeftHalfPS; RenderTargetWriteMask = 0; StencilEnable = true; StencilPass = REPLACE; StencilRef = 1; }
    pass { VertexShader = WholeScreenVS; PixelShader = RedPS; StencilEnable = true; StencilFunc = EQUAL; StencilRef = 1; }
}

technique LeavesHalfInSrgb
{
    pass { VertexShader = WholeScreenVS; PixelShader = QuarterRedLeftHalfPS; SRGBWriteEnable = true; }
}

technique MixesSrgbAndLinear
{
    pass { VertexShader = WholeScreenVS; PixelShader = RedLeftHalfPS; }
    pass { VertexShader = WholeScreenVS; PixelShader = QuarterRedRightHalfPS; SRGBWriteEnable = true; }
}

technique DrawsAStrip
{
    pass { VertexShader = LeftHalfStripVS; PixelShader = RedPS; PrimitiveTopology = TRIANGLESTRIP; VertexCount = 4; }
}

technique DrawsNoColor
{
    pass { VertexShader = WholeScreenVS; PixelShader = NoColorPS; }
}

technique KeepsEachQuarter
{
    pass { VertexShader = WholeScreenVS; PixelShader = EachQuarterPS; }
    pass { VertexShader = OffTheScreenVS; PixelShader = RedPS; }
}

technique WritesDepth
{
    pass { VertexShader = WholeScreenVS; PixelShader = RedLeftHalfWithDepthPS; }
}

technique KeepsTexture
{
    pass { VertexShader = WholeScreenVS; PixelShader = GreenAtTheStartPS; RenderTarget = KeptTex; }
    pass { VertexShader = WholeScreenVS; PixelShader = ShowKeptPS; }
}

technique KeepsItsResult
{
    pass { VertexShader = WholeScreenVS; PixelShader = GreenOnceItsResultWasKeptPS; }
    pass { VertexShader = WholeScreenVS; PixelShader = PicturePS; RenderTarget = KeptTex; }
}

technique KeepsItsSecondResult
{
    pass { VertexShader = WholeScreenVS; PixelShader = BluePS; }
    pass { VertexShader = WholeScreenVS; PixelShader = GreenOnceItsResultWasKeptPS; }
    pass { VertexShader = WholeScreenVS; PixelShader = PicturePS; RenderTarget = KeptTex; }
}

technique BlendsOneTarget
{
    pass { VertexShader = WholeScreenVS; PixelShader = QuarterToBothPS; RenderTarget0 = FirstTex; RenderTarget1 = SecondTex; }
    pass { VertexShader = WholeScreenVS; PixelShader = QuarterToBothPS; RenderTarget0 = FirstTex; RenderTarget1 = SecondTex; BlendEnable1 = true; SrcBlend1 = ONE; DestBlend1 = ONE; }
    pass { VertexShader = WholeScreenVS; PixelShader = ShowBothPS; }
}

technique ReadsInTheVertexShader
{
    pass { VertexShader = PictureColorVS; PixelShader = PassedColorPS; RenderTarget = KeptTex; }
    pass { VertexShader = KeptColorVS; PixelShader = PassedColorPS; }
}

technique ReadsInTheComputeShader
{
    pass
    {
        ComputeShader = PictureColorCS<8, 8>;
        DispatchSizeX = (BUFFER_WIDTH + 7) / 8;
        DispatchSizeY = (BUFFER_HEIGHT + 7) / 8;
    }
    pass { VertexShader = WholeScreenVS; PixelShader = ComputedPS; }
}

technique SamplesWhatComputeWrote
{
    pass
    {
        ComputeShader = PictureColorCS<8, 8>;
        DispatchSizeX = (BUFFER_WIDTH + 7) / 8;
        DispatchSizeY = (BUFFER_HEIGHT + 7) / 8;
    }
    pass
    {
        ComputeShader = ComputedColorCS<8, 8>;
        DispatchSizeX = (BUFFER_WIDTH + 7) / 8;
        DispatchSizeY = (BUFFER_HEIGHT + 7) / 8;
    }
    pass { VertexShader = WholeScreenVS; PixelShader = ComputedAgainPS; }
}

technique ReadsTheMipsComputeLeft
{
    pass { ComputeShader = GreenCS<8, 8>; DispatchSizeX = 8; DispatchSizeY = 8; }
    pass { VertexShader = WholeScreenVS; PixelShader = SmallestMipPS; }
}

technique FiltersTheMipsOfAFile
{
    pass { ComputeShader = GreenStripesCS<8, 8>; DispatchSizeX = 8; DispatchSizeY = 8; }
    pass { VertexShader = WholeScreenVS; PixelShader = SmallerMipOfTheFilePS; }
}
