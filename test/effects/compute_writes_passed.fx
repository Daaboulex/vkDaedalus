texture2D PassedBackBufferTex : COLOR;
sampler2D PassedBackBuffer { Texture = PassedBackBufferTex; };

texture2D PassedTex { Width = 1280; Height = 720; Format = RGBA16F; };
sampler2D PassedSampler { Texture = PassedTex; };
storage2D PassedStorage { Texture = PassedTex; };

void PassedVS(uint id : SV_VertexID, out float4 pos : SV_Position, out float2 uv : TEXCOORD)
{
    uv.x = (id == 2) ? 2.0 : 0.0;
    uv.y = (id == 1) ? 2.0 : 0.0;
    pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

void PassedStore(storage2D target, int2 at, float4 value)
{
    tex2Dstore(target, at, value);
}

void PassedCS(uint3 tid : SV_DispatchThreadID)
{
    PassedStore(PassedStorage, int2(tid.xy), tex2Dfetch(PassedBackBuffer, int2(tid.xy)));
}

float4 PassedPS(float4 pos : SV_Position, float2 uv : TEXCOORD) : SV_Target
{
    return tex2D(PassedSampler, uv);
}

technique ComputeWritesPassed
{
    pass
    {
        ComputeShader = PassedCS<8, 8>;
        DispatchSizeX = 160;
        DispatchSizeY = 90;
    }
    pass
    {
        VertexShader = PassedVS;
        PixelShader  = PassedPS;
    }
}
