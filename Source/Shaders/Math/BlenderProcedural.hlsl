// SPDX-FileCopyrightText: 2011-2022 Blender Foundation
// SPDX-FileCopyrightText: 2009-2010 Sony Pictures Imageworks Inc., et al.
// SPDX-License-Identifier: Apache-2.0 AND BSD-3-Clause
// Adapted for HLSL from Blender 4.2 Cycles hash, brick, magic and colour utilities.
// See BlenderNoise.LICENSE.txt and BlenderProcedural.LICENSE.txt.
#ifndef FLAX_BLENDER_PROCEDURAL
#define FLAX_BLENDER_PROCEDURAL
float BU_Smooth(float t){t=saturate(t);return t*t*(3-2*t);}
int BU_FloorInt(float x){return (int)floor(x);}
float reduce_add(float2 v){return v.x+v.y;}
float reduce_add(float3 v){return v.x+v.y+v.z;}
float reduce_add(float4 v){return v.x+v.y+v.z+v.w;}
float reduce_max(float2 v){return max(v.x,v.y);}
float reduce_max(float3 v){return max(v.x,max(v.y,v.z));}
float reduce_max(float4 v){return max(max(v.x,v.y),max(v.z,v.w));}
float hash_float_to_float(float x){return BlenderNoiseHashFloat(x);}
float hash_float2_to_float(float2 x){return BlenderNoiseHashFloat(x);}
float hash_float3_to_float(float3 x){return (float)BlenderNoiseHash(asuint(x.x),asuint(x.y),asuint(x.z))/4294967295.0;}
float hash_float4_to_float(float4 x){return (float)BU_Hash4(asuint(x))/4294967295.0;}
float2 hash_float2_to_float2(float2 x){return float2(hash_float2_to_float(x),hash_float3_to_float(float3(x,1)));}
float4 hash_float4_to_float4(float4 x){return float4(hash_float4_to_float(x),hash_float4_to_float(x.wxyz),hash_float4_to_float(x.zwxy),hash_float4_to_float(x.yzwx));}
float3 hash_float_to_float3(float k)
{
  return float3(hash_float_to_float(k),
                     hash_float2_to_float(float2(k, 1.0)),
                     hash_float2_to_float(float2(k, 2.0)));
}
float3 hash_float2_to_float3(float2 k)
{
  return float3(hash_float2_to_float(k),
                     hash_float3_to_float(float3(k.x, k.y, 1.0)),
                     hash_float3_to_float(float3(k.x, k.y, 2.0)));
}
float3 hash_float3_to_float3(float3 k)
{
  return float3(hash_float3_to_float(k),
                     hash_float4_to_float(float4(k.x, k.y, k.z, 1.0)),
                     hash_float4_to_float(float4(k.x, k.y, k.z, 2.0)));
}
float3 hash_float4_to_float3(float4 k)
{
  return float3(hash_float4_to_float(k),
                     hash_float4_to_float(float4(k.z, k.x, k.w, k.y)),
                     hash_float4_to_float(float4(k.w, k.z, k.y, k.x)));
}
float brick_noise(uint n) /* fast integer noise */
{
  uint nn;
  n = (n + 1013) & 0x7fffffff;
  n = (n >> 13) ^ n;
  nn = (n * (n * n * 60493 + 19990303) + 1376312589) & 0x7fffffff;
  return 0.5f * ((float)nn / 1073741824.0f);
}
float2 svm_brick(float3 p,
                                         float mortar_size,
                                         float mortar_smooth,
                                         float bias,
                                         float brick_width,
                                         float row_height,
                                         float offset_amount,
                                         int offset_frequency,
                                         float squash_amount,
                                         int squash_frequency)
{
  int bricknum, rownum;
  float offset = 0.0f;
  float x, y;

  rownum = BU_FloorInt(p.y / row_height);

  if (offset_frequency && squash_frequency) {
    brick_width *= (rownum % squash_frequency) ? 1.0f : squash_amount;           /* squash */
    offset = (rownum % offset_frequency) ? 0.0f : (brick_width * offset_amount); /* offset */
  }

  bricknum = BU_FloorInt((p.x + offset) / brick_width);

  x = (p.x + offset) - brick_width * bricknum;
  y = p.y - row_height * rownum;

  float tint = saturate((brick_noise((rownum << 16) + (bricknum & 0xFFFF)) + bias));
  float min_dist = min(min(x, y), min(brick_width - x, row_height - y));

  float mortar;
  if (min_dist >= mortar_size) {
    mortar = 0.0f;
  }
  else if (mortar_smooth == 0.0f) {
    mortar = 1.0f;
  }
  else {
    min_dist = 1.0f - min_dist / mortar_size;
    mortar = BU_Smooth(min_dist / mortar_smooth);
  }

  return float2(tint, mortar);
}
float3 svm_magic(float3 p, float scale, int n, float distortion)
{
  /*
   * Prevent NaNs due to input p
   * Sin and Cosine are periodic about [0 2*PI) so the following
   * will yield a more accurate result. As it stops the input values
   * going out of range for floats which caused a NaN. The
   * calculation of (px + py + pz)*5 can cause an Inf when one or more
   * values are very large the cos or sin of this results in a NaN
   * It also addresses the case where one dimension is large relative
   * to another which caused banding due to the loss of precision in the
   * smaller value. This is due to the value in the -2*PI to 2*PI range
   * effectively being lost due to floating point precision.
   */
  float px = fmod(p.x, 6.28318530718);
  float py = fmod(p.y, 6.28318530718);
  float pz = fmod(p.z, 6.28318530718);

  float x = sin((px + py + pz) * 5.0f * scale);
  float y = cos((-px + py - pz) * 5.0f * scale);
  float z = -cos((-px - py + pz) * 5.0f * scale);

  if (n > 0) {
    x *= distortion;
    y *= distortion;
    z *= distortion;
    y = -cos(x - y + z);
    y *= distortion;

    if (n > 1) {
      x = cos(x - y - z);
      x *= distortion;

      if (n > 2) {
        z = sin(-x - y - z);
        z *= distortion;

        if (n > 3) {
          x = -cos(-x + y - z);
          x *= distortion;

          if (n > 4) {
            y = -sin(-x + y + z);
            y *= distortion;

            if (n > 5) {
              y = -cos(-x + y + z);
              y *= distortion;

              if (n > 6) {
                x = cos(x + y + z);
                x *= distortion;

                if (n > 7) {
                  z = sin(x + y - z);
                  z *= distortion;

                  if (n > 8) {
                    x = -cos(-x - y + z);
                    x *= distortion;

                    if (n > 9) {
                      y = -sin(x - y + z);
                      y *= distortion;
                    }
                  }
                }
              }
            }
          }
        }
      }
    }
  }

  if (distortion != 0.0f) {
    distortion *= 2.0f;
    x /= distortion;
    y /= distortion;
    z /= distortion;
  }

  return float3(0.5f - x, 0.5f - y, 0.5f - z);
}
static const float blackbody_table_r[7][3]={
 {1.61919106e+03f, -2.05010916e-03f, 5.02995757e+00f},
 {2.48845471e+03f, -1.11330907e-03f, 3.22621544e+00f},
 {3.34143193e+03f, -4.86551192e-04f, 1.76486769e+00f},
 {4.09461742e+03f, -1.27446582e-04f, 7.25731635e-01f},
 {4.67028036e+03f, 2.91258199e-05f, 1.26703442e-01f},
 {4.59509185e+03f, 2.87495649e-05f, 1.50345020e-01f},
 {3.78717450e+03f, 9.35907826e-06f, 3.99075871e-01f}
};
static const float blackbody_table_g[7][3]={
 {-4.88999748e+02f, 6.04330754e-04f, -7.55807526e-02f},
 {-7.55994277e+02f, 3.16730098e-04f, 4.78306139e-01f},
 {-1.02363977e+03f, 1.20223470e-04f, 9.36662319e-01f},
 {-1.26571316e+03f, 4.87340896e-06f, 1.27054498e+00f},
 {-1.42529332e+03f, -4.01150431e-05f, 1.43972784e+00f},
 {-1.17554822e+03f, -2.16378048e-05f, 1.30408023e+00f},
 {-5.00799571e+02f, -4.59832026e-06f, 1.09098763e+00f}
};
static const float blackbody_table_b[7][4]={
 {5.96945309e-11f, -4.85742887e-08f, -9.70622247e-05f, -4.07936148e-03f},
 {2.40430366e-11f, 5.55021075e-08f, -1.98503712e-04f, 2.89312858e-02f},
 {-1.40949732e-11f, 1.89878968e-07f, -3.56632824e-04f, 9.10767778e-02f},
 {-3.61460868e-11f, 2.84822009e-07f, -4.93211319e-04f, 1.56723440e-01f},
 {-1.97075738e-11f, 1.75359352e-07f, -2.50542825e-04f, -2.22783266e-02f},
 {-1.61997957e-13f, -1.64216008e-08f, 3.86216271e-04f, -7.38077418e-01f},
 {6.72650283e-13f, -2.73078809e-08f, 4.24098264e-04f, -7.52335691e-01f}
};
static const float cie_color_match[81][3]={
  {0.0014f, 0.0000f, 0.0065f}, {0.0022f, 0.0001f, 0.0105f}, {0.0042f, 0.0001f, 0.0201f},
  {0.0076f, 0.0002f, 0.0362f}, {0.0143f, 0.0004f, 0.0679f}, {0.0232f, 0.0006f, 0.1102f},
  {0.0435f, 0.0012f, 0.2074f}, {0.0776f, 0.0022f, 0.3713f}, {0.1344f, 0.0040f, 0.6456f},
  {0.2148f, 0.0073f, 1.0391f}, {0.2839f, 0.0116f, 1.3856f}, {0.3285f, 0.0168f, 1.6230f},
  {0.3483f, 0.0230f, 1.7471f}, {0.3481f, 0.0298f, 1.7826f}, {0.3362f, 0.0380f, 1.7721f},
  {0.3187f, 0.0480f, 1.7441f}, {0.2908f, 0.0600f, 1.6692f}, {0.2511f, 0.0739f, 1.5281f},
  {0.1954f, 0.0910f, 1.2876f}, {0.1421f, 0.1126f, 1.0419f}, {0.0956f, 0.1390f, 0.8130f},
  {0.0580f, 0.1693f, 0.6162f}, {0.0320f, 0.2080f, 0.4652f}, {0.0147f, 0.2586f, 0.3533f},
  {0.0049f, 0.3230f, 0.2720f}, {0.0024f, 0.4073f, 0.2123f}, {0.0093f, 0.5030f, 0.1582f},
  {0.0291f, 0.6082f, 0.1117f}, {0.0633f, 0.7100f, 0.0782f}, {0.1096f, 0.7932f, 0.0573f},
  {0.1655f, 0.8620f, 0.0422f}, {0.2257f, 0.9149f, 0.0298f}, {0.2904f, 0.9540f, 0.0203f},
  {0.3597f, 0.9803f, 0.0134f}, {0.4334f, 0.9950f, 0.0087f}, {0.5121f, 1.0000f, 0.0057f},
  {0.5945f, 0.9950f, 0.0039f}, {0.6784f, 0.9786f, 0.0027f}, {0.7621f, 0.9520f, 0.0021f},
  {0.8425f, 0.9154f, 0.0018f}, {0.9163f, 0.8700f, 0.0017f}, {0.9786f, 0.8163f, 0.0014f},
  {1.0263f, 0.7570f, 0.0011f}, {1.0567f, 0.6949f, 0.0010f}, {1.0622f, 0.6310f, 0.0008f},
  {1.0456f, 0.5668f, 0.0006f}, {1.0026f, 0.5030f, 0.0003f}, {0.9384f, 0.4412f, 0.0002f},
  {0.8544f, 0.3810f, 0.0002f}, {0.7514f, 0.3210f, 0.0001f}, {0.6424f, 0.2650f, 0.0000f},
  {0.5419f, 0.2170f, 0.0000f}, {0.4479f, 0.1750f, 0.0000f}, {0.3608f, 0.1382f, 0.0000f},
  {0.2835f, 0.1070f, 0.0000f}, {0.2187f, 0.0816f, 0.0000f}, {0.1649f, 0.0610f, 0.0000f},
  {0.1212f, 0.0446f, 0.0000f}, {0.0874f, 0.0320f, 0.0000f}, {0.0636f, 0.0232f, 0.0000f},
  {0.0468f, 0.0170f, 0.0000f}, {0.0329f, 0.0119f, 0.0000f}, {0.0227f, 0.0082f, 0.0000f},
  {0.0158f, 0.0057f, 0.0000f}, {0.0114f, 0.0041f, 0.0000f}, {0.0081f, 0.0029f, 0.0000f},
  {0.0058f, 0.0021f, 0.0000f}, {0.0041f, 0.0015f, 0.0000f}, {0.0029f, 0.0010f, 0.0000f},
  {0.0020f, 0.0007f, 0.0000f}, {0.0014f, 0.0005f, 0.0000f}, {0.0010f, 0.0004f, 0.0000f},
  {0.0007f, 0.0002f, 0.0000f}, {0.0005f, 0.0002f, 0.0000f}, {0.0003f, 0.0001f, 0.0000f},
  {0.0002f, 0.0001f, 0.0000f}, {0.0002f, 0.0001f, 0.0000f}, {0.0001f, 0.0000f, 0.0000f},
  {0.0001f, 0.0000f, 0.0000f}, {0.0001f, 0.0000f, 0.0000f}, {0.0000f, 0.0000f, 0.0000f}
};
float3 svm_math_blackbody_color_rec709(float t)
{
  /* Calculate color in range 800..12000 using an approximation
   * a/x+bx+c for R and G and ((at + b)t + c)t + d) for B.
   *
   * The result of this can be negative to support gamut wider than
   * than rec.709, just needs to be clamped. */

  if (t >= 12000.0f) {
    return float3(0.8262954810464208f, 0.9945080501520986f, 1.566307710274283f);
  }
  else if (t < 800.0f) {
    /* Arbitrary lower limit where light is very dim, matching OSL. */
    return float3(5.413294490189271f, -0.20319390035873933f, -0.0822535242887164f);
  }

  int i = (t >= 6365.0f) ? 6 :
          (t >= 3315.0f) ? 5 :
          (t >= 1902.0f) ? 4 :
          (t >= 1449.0f) ? 3 :
          (t >= 1167.0f) ? 2 :
          (t >= 965.0f)  ? 1 :
                           0;

  
  
  

  const float t_inv = 1.0f / t;
  return float3(blackbody_table_r[i][0] * t_inv + blackbody_table_r[i][1] * t + blackbody_table_r[i][2],
                     blackbody_table_g[i][0] * t_inv + blackbody_table_g[i][1] * t + blackbody_table_g[i][2],
                     ((blackbody_table_b[i][0] * t + blackbody_table_b[i][1]) * t + blackbody_table_b[i][2]) * t + blackbody_table_b[i][3]);
}
float3 BU_Wavelength(float wavelength)
{
    float index=(wavelength-380)/5;int i=(int)index;if(i<0||i>=80)return 0;
    float3 xyz=lerp(float3(cie_color_match[i][0],cie_color_match[i][1],cie_color_match[i][2]),float3(cie_color_match[i+1][0],cie_color_match[i+1][1],cie_color_match[i+1][2]),index-i);
    return max(float3(dot(xyz,float3(3.2404542,-1.5371385,-.4985314)),dot(xyz,float3(-.9692660,1.8760108,.0415560)),dot(xyz,float3(.0556434,-.2040259,1.0572252)))/2.52,0);
}
float4 BU_Brick(float3 p,float4 c1,float4 c2,float4 mortar,float scale,float size,float smoothness,float bias,float width,float height,float offset,int offsetFrequency,float squash,int squashFrequency)
{
    float2 f=svm_brick(p*scale,size,smoothness,bias,max(width,1e-8),max(height,1e-8),offset,offsetFrequency,squash,squashFrequency);
    return float4(lerp(lerp(c1.rgb,c2.rgb,f.x),mortar.rgb,f.y),f.y);
}
#endif
