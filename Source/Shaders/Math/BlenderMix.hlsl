// SPDX-FileCopyrightText: 2011-2022 Blender Foundation
// SPDX-License-Identifier: Apache-2.0
// Blender 4.2 Cycles colour blending, adapted to HLSL.
// See BlenderProcedural.LICENSE.txt.
#ifndef FLAX_BLENDER_MIX
#define FLAX_BLENDER_MIX
float3 svm_mix_blend(float t, float3 col1, float3 col2)
{
  return lerp(col1, col2, t);
}
float3 svm_mix_dark(float t, float3 col1, float3 col2)
{
  return lerp(col1, min(col1, col2), t);
}
float3 svm_mix_mul(float t, float3 col1, float3 col2)
{
  return lerp(col1, col1 * col2, t);
}
float3 svm_mix_burn(float t, float3 col1, float3 col2)
{
  float tmp, tm = 1.0f - t;

  float3 outcol = col1;

  tmp = tm + t * col2.x;
  if (tmp <= 0.0f)
    outcol.x = 0.0f;
  else if ((tmp = (1.0f - (1.0f - outcol.x) / tmp)) < 0.0f)
    outcol.x = 0.0f;
  else if (tmp > 1.0f)
    outcol.x = 1.0f;
  else
    outcol.x = tmp;

  tmp = tm + t * col2.y;
  if (tmp <= 0.0f)
    outcol.y = 0.0f;
  else if ((tmp = (1.0f - (1.0f - outcol.y) / tmp)) < 0.0f)
    outcol.y = 0.0f;
  else if (tmp > 1.0f)
    outcol.y = 1.0f;
  else
    outcol.y = tmp;

  tmp = tm + t * col2.z;
  if (tmp <= 0.0f)
    outcol.z = 0.0f;
  else if ((tmp = (1.0f - (1.0f - outcol.z) / tmp)) < 0.0f)
    outcol.z = 0.0f;
  else if (tmp > 1.0f)
    outcol.z = 1.0f;
  else
    outcol.z = tmp;

  return outcol;
}
float3 svm_mix_light(float t, float3 col1, float3 col2)
{
  return lerp(col1, max(col1, col2), t);
}
float3 svm_mix_screen(float t, float3 col1, float3 col2)
{
  float tm = 1.0f - t;
  float3 one = float3(1.0f, 1.0f, 1.0f);
  float3 tm3 = float3(tm, tm, tm);

  return one - (tm3 + t * (one - col2)) * (one - col1);
}
float3 svm_mix_dodge(float t, float3 col1, float3 col2)
{
  float3 outcol = col1;

  if (outcol.x != 0.0f) {
    float tmp = 1.0f - t * col2.x;
    if (tmp <= 0.0f)
      outcol.x = 1.0f;
    else if ((tmp = outcol.x / tmp) > 1.0f)
      outcol.x = 1.0f;
    else
      outcol.x = tmp;
  }
  if (outcol.y != 0.0f) {
    float tmp = 1.0f - t * col2.y;
    if (tmp <= 0.0f)
      outcol.y = 1.0f;
    else if ((tmp = outcol.y / tmp) > 1.0f)
      outcol.y = 1.0f;
    else
      outcol.y = tmp;
  }
  if (outcol.z != 0.0f) {
    float tmp = 1.0f - t * col2.z;
    if (tmp <= 0.0f)
      outcol.z = 1.0f;
    else if ((tmp = outcol.z / tmp) > 1.0f)
      outcol.z = 1.0f;
    else
      outcol.z = tmp;
  }

  return outcol;
}
float3 svm_mix_add(float t, float3 col1, float3 col2)
{
  return lerp(col1, col1 + col2, t);
}
float3 svm_mix_overlay(float t, float3 col1, float3 col2)
{
  float tm = 1.0f - t;

  float3 outcol = col1;

  if (outcol.x < 0.5f)
    outcol.x *= tm + 2.0f * t * col2.x;
  else
    outcol.x = 1.0f - (tm + 2.0f * t * (1.0f - col2.x)) * (1.0f - outcol.x);

  if (outcol.y < 0.5f)
    outcol.y *= tm + 2.0f * t * col2.y;
  else
    outcol.y = 1.0f - (tm + 2.0f * t * (1.0f - col2.y)) * (1.0f - outcol.y);

  if (outcol.z < 0.5f)
    outcol.z *= tm + 2.0f * t * col2.z;
  else
    outcol.z = 1.0f - (tm + 2.0f * t * (1.0f - col2.z)) * (1.0f - outcol.z);

  return outcol;
}
float3 svm_mix_soft(float t, float3 col1, float3 col2)
{
  float tm = 1.0f - t;

  float3 one = float3(1.0f, 1.0f, 1.0f);
  float3 scr = one - (one - col2) * (one - col1);

  return tm * col1 + t * ((one - col1) * col2 * col1 + col1 * scr);
}
float3 svm_mix_linear(float t, float3 col1, float3 col2)
{
  return col1 + t * (2.0f * col2 + float3(-1.0f, -1.0f, -1.0f));
}
float3 svm_mix_diff(float t, float3 col1, float3 col2)
{
  return lerp(col1, abs(col1 - col2), t);
}
float3 svm_mix_exclusion(float t, float3 col1, float3 col2)
{
  return max(lerp(col1, col1 + col2 - 2.0f * col1 * col2, t), float3(0,0,0));
}
float3 svm_mix_sub(float t, float3 col1, float3 col2)
{
  return lerp(col1, col1 - col2, t);
}
float3 svm_mix_div(float t, float3 col1, float3 col2)
{
  float tm = 1.0f - t;

  float3 outcol = col1;

  if (col2.x != 0.0f)
    outcol.x = tm * outcol.x + t * outcol.x / col2.x;
  if (col2.y != 0.0f)
    outcol.y = tm * outcol.y + t * outcol.y / col2.y;
  if (col2.z != 0.0f)
    outcol.z = tm * outcol.z + t * outcol.z / col2.z;

  return outcol;
}
float3 svm_mix_hue(float t, float3 col1, float3 col2)
{
  float3 outcol = col1;

  float3 hsv2 = BU_RGBToHSV(col2);

  if (hsv2.y != 0.0f) {
    float3 hsv = BU_RGBToHSV(outcol);
    hsv.x = hsv2.x;
    float3 tmp = BU_HSVToRGB(hsv);

    outcol = lerp(outcol, tmp, t);
  }

  return outcol;
}
float3 svm_mix_sat(float t, float3 col1, float3 col2)
{
  float tm = 1.0f - t;

  float3 outcol = col1;

  float3 hsv = BU_RGBToHSV(outcol);

  if (hsv.y != 0.0f) {
    float3 hsv2 = BU_RGBToHSV(col2);

    hsv.y = tm * hsv.y + t * hsv2.y;
    outcol = BU_HSVToRGB(hsv);
  }

  return outcol;
}
float3 svm_mix_color(float t, float3 col1, float3 col2)
{
  float3 outcol = col1;
  float3 hsv2 = BU_RGBToHSV(col2);

  if (hsv2.y != 0.0f) {
    float3 hsv = BU_RGBToHSV(outcol);
    hsv.x = hsv2.x;
    hsv.y = hsv2.y;
    float3 tmp = BU_HSVToRGB(hsv);

    outcol = lerp(outcol, tmp, t);
  }

  return outcol;
}
float3 svm_mix_val(float t, float3 col1, float3 col2)
{
  float tm = 1.0f - t;

  float3 hsv = BU_RGBToHSV(col1);
  float3 hsv2 = BU_RGBToHSV(col2);

  hsv.z = tm * hsv.z + t * hsv2.z;

  return BU_HSVToRGB(hsv);
}
float4 BU_MixColor(float4 a,float4 b,float f,int mode,bool bounded)
{
    float3 result=0;
    switch(mode)
    {
    case 0:result=svm_mix_blend(f,a.rgb,b.rgb);break;
    case 1:result=svm_mix_dark(f,a.rgb,b.rgb);break;
    case 2:result=svm_mix_mul(f,a.rgb,b.rgb);break;
    case 3:result=svm_mix_burn(f,a.rgb,b.rgb);break;
    case 4:result=svm_mix_light(f,a.rgb,b.rgb);break;
    case 5:result=svm_mix_screen(f,a.rgb,b.rgb);break;
    case 6:result=svm_mix_dodge(f,a.rgb,b.rgb);break;
    case 7:result=svm_mix_add(f,a.rgb,b.rgb);break;
    case 8:result=svm_mix_overlay(f,a.rgb,b.rgb);break;
    case 9:result=svm_mix_soft(f,a.rgb,b.rgb);break;
    case 10:result=svm_mix_linear(f,a.rgb,b.rgb);break;
    case 11:result=svm_mix_diff(f,a.rgb,b.rgb);break;
    case 12:result=svm_mix_exclusion(f,a.rgb,b.rgb);break;
    case 13:result=svm_mix_sub(f,a.rgb,b.rgb);break;
    case 14:result=svm_mix_div(f,a.rgb,b.rgb);break;
    case 15:result=svm_mix_hue(f,a.rgb,b.rgb);break;
    case 16:result=svm_mix_sat(f,a.rgb,b.rgb);break;
    case 17:result=svm_mix_color(f,a.rgb,b.rgb);break;
    case 18:result=svm_mix_val(f,a.rgb,b.rgb);break;
    }
    return float4(bounded?saturate(result):result,a.a);
}
#endif
