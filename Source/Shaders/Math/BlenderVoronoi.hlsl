// SPDX-FileCopyrightText: 2011-2022 Blender Foundation
// SPDX-FileCopyrightText: 2013 Inigo Quilez
// SPDX-License-Identifier: Apache-2.0 AND MIT
// Blender 4.2 Cycles Voronoi, adapted to SM5 HLSL overloads.
// See BlenderProcedural.LICENSE.txt.
#ifndef FLAX_BLENDER_VORONOI
#define FLAX_BLENDER_VORONOI
#include "./Flax/Math/BlenderUtility.hlsl"
float4 BU_Div(float4 a,float b){return b!=0?a/b:0;}
struct VoronoiParams {
  float scale;
  float detail;
  float roughness;
  float lacunarity;
  float smoothness;
  float exponent;
  float randomness;
  float max_distance;
  bool normalize;
  int feature;
  int metric;
};

struct VoronoiOutput {
  float distance;
  float3 color;
  float4 position;
};

/* ***** Distances ***** */

float voronoi_distance(const float a, const float b)
{
  return abs(b - a);
}


float voronoi_distance(const float2 a, const float2 b, VoronoiParams params)
{
  if (params.metric == 0) {
    return distance(a, b);
  }
  else if (params.metric == 1) {
    return reduce_add(abs(a - b));
  }
  else if (params.metric == 2) {
    return reduce_max(abs(a - b));
  }
  else if (params.metric == 3) {
    return pow(reduce_add(pow(abs(a - b), params.exponent)), 1.0f / params.exponent);
  }
  else {
    return 0.0f;
  }
}

float voronoi_distance(const float3 a, const float3 b, VoronoiParams params)
{
  if (params.metric == 0) {
    return distance(a, b);
  }
  else if (params.metric == 1) {
    return reduce_add(abs(a - b));
  }
  else if (params.metric == 2) {
    return reduce_max(abs(a - b));
  }
  else if (params.metric == 3) {
    return pow(reduce_add(pow(abs(a - b), params.exponent)), 1.0f / params.exponent);
  }
  else {
    return 0.0f;
  }
}

float voronoi_distance(const float4 a, const float4 b, VoronoiParams params)
{
  if (params.metric == 0) {
    return distance(a, b);
  }
  else if (params.metric == 1) {
    return reduce_add(abs(a - b));
  }
  else if (params.metric == 2) {
    return reduce_max(abs(a - b));
  }
  else if (params.metric == 3) {
    return pow(reduce_add(pow(abs(a - b), params.exponent)), 1.0f / params.exponent);
  }
  else {
    return 0.0f;
  }
}

/* **** 1D Voronoi **** */

float4 voronoi_position(const float coord)
{
  return float4(0.0f, 0.0f, 0.0f, coord);
}

VoronoiOutput voronoi_f1(VoronoiParams params, const float coord)
{
  float cellPosition = floor(coord);
  float localPosition = coord - cellPosition;

  float minDistance = 3.402823466e+38;
  float targetOffset = 0.0f;
  float targetPosition = 0.0f;
  for (int i = -1; i <= 1; i++) {
    float cellOffset = i;
    float pointPosition = cellOffset +
                          hash_float_to_float(cellPosition + cellOffset) * params.randomness;
    float distanceToPoint = voronoi_distance(pointPosition, localPosition);
    if (distanceToPoint < minDistance) {
      targetOffset = cellOffset;
      minDistance = distanceToPoint;
      targetPosition = pointPosition;
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = minDistance;
  octave.color = hash_float_to_float3(cellPosition + targetOffset);
  octave.position = voronoi_position(targetPosition + cellPosition);
  return octave;
}

VoronoiOutput voronoi_smooth_f1(VoronoiParams params,
                                           const float coord)
{
  float cellPosition = floor(coord);
  float localPosition = coord - cellPosition;

  float smoothDistance = 0.0f;
  float smoothPosition = 0.0f;
  float3 smoothColor = float3(0.0f, 0.0f, 0.0f);
  float h = -1.0f;
  for (int i = -2; i <= 2; i++) {
    float cellOffset = i;
    float pointPosition = cellOffset +
                          hash_float_to_float(cellPosition + cellOffset) * params.randomness;
    float distanceToPoint = voronoi_distance(pointPosition, localPosition);
    h = h == -1.0f ?
            1.0f :
            smoothstep(
                0.0f, 1.0f, 0.5f + 0.5f * (smoothDistance - distanceToPoint) / params.smoothness);
    float correctionFactor = params.smoothness * h * (1.0f - h);
    smoothDistance = lerp(smoothDistance, distanceToPoint, h) - correctionFactor;
    correctionFactor /= 1.0f + 3.0f * params.smoothness;
    float3 cellColor = hash_float_to_float3(cellPosition + cellOffset);
    smoothColor = lerp(smoothColor, cellColor, h) - correctionFactor;
    smoothPosition = lerp(smoothPosition, pointPosition, h) - correctionFactor;
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = smoothDistance;
  octave.color = smoothColor;
  octave.position = voronoi_position(cellPosition + smoothPosition);
  return octave;
}

VoronoiOutput voronoi_f2(VoronoiParams params, const float coord)
{
  float cellPosition = floor(coord);
  float localPosition = coord - cellPosition;

  float distanceF1 = 3.402823466e+38;
  float distanceF2 = 3.402823466e+38;
  float offsetF1 = 0.0f;
  float positionF1 = 0.0f;
  float offsetF2 = 0.0f;
  float positionF2 = 0.0f;
  for (int i = -1; i <= 1; i++) {
    float cellOffset = i;
    float pointPosition = cellOffset +
                          hash_float_to_float(cellPosition + cellOffset) * params.randomness;
    float distanceToPoint = voronoi_distance(pointPosition, localPosition);
    if (distanceToPoint < distanceF1) {
      distanceF2 = distanceF1;
      distanceF1 = distanceToPoint;
      offsetF2 = offsetF1;
      offsetF1 = cellOffset;
      positionF2 = positionF1;
      positionF1 = pointPosition;
    }
    else if (distanceToPoint < distanceF2) {
      distanceF2 = distanceToPoint;
      offsetF2 = cellOffset;
      positionF2 = pointPosition;
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = distanceF2;
  octave.color = hash_float_to_float3(cellPosition + offsetF2);
  octave.position = voronoi_position(positionF2 + cellPosition);
  return octave;
}

float voronoi_distance_to_edge(VoronoiParams params,
                                          const float coord)
{
  float cellPosition = floor(coord);
  float localPosition = coord - cellPosition;

  float midPointPosition = hash_float_to_float(cellPosition) * params.randomness;
  float leftPointPosition = -1.0f + hash_float_to_float(cellPosition - 1.0f) * params.randomness;
  float rightPointPosition = 1.0f + hash_float_to_float(cellPosition + 1.0f) * params.randomness;
  float distanceToMidLeft = abs((midPointPosition + leftPointPosition) / 2.0f - localPosition);
  float distanceToMidRight = abs((midPointPosition + rightPointPosition) / 2.0f - localPosition);

  return min(distanceToMidLeft, distanceToMidRight);
}

float voronoi_n_sphere_radius(VoronoiParams params,
                                         const float coord)
{
  float cellPosition = floor(coord);
  float localPosition = coord - cellPosition;

  float closestPoint = 0.0f;
  float closestPointOffset = 0.0f;
  float minDistance = 3.402823466e+38;
  for (int i = -1; i <= 1; i++) {
    float cellOffset = i;
    float pointPosition = cellOffset +
                          hash_float_to_float(cellPosition + cellOffset) * params.randomness;
    float distanceToPoint = abs(pointPosition - localPosition);
    if (distanceToPoint < minDistance) {
      minDistance = distanceToPoint;
      closestPoint = pointPosition;
      closestPointOffset = cellOffset;
    }
  }

  minDistance = 3.402823466e+38;
  float closestPointToClosestPoint = 0.0f;
  for (int i = -1; i <= 1; i++) {
    if (i == 0) {
      continue;
    }
    float cellOffset = i + closestPointOffset;
    float pointPosition = cellOffset +
                          hash_float_to_float(cellPosition + cellOffset) * params.randomness;
    float distanceToPoint = abs(closestPoint - pointPosition);
    if (distanceToPoint < minDistance) {
      minDistance = distanceToPoint;
      closestPointToClosestPoint = pointPosition;
    }
  }

  return abs(closestPointToClosestPoint - closestPoint) / 2.0f;
}

/* **** 2D Voronoi **** */

float4 voronoi_position(const float2 coord)
{
  return float4(coord.x, coord.y, 0.0f, 0.0f);
}

VoronoiOutput voronoi_f1(VoronoiParams params, const float2 coord)
{
  float2 cellPosition = floor(coord);
  float2 localPosition = coord - cellPosition;

  float minDistance = 3.402823466e+38;
  float2 targetOffset = float2(0.0f, 0.0f);
  float2 targetPosition = float2(0.0f, 0.0f);
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      float2 cellOffset = float2(i, j);
      float2 pointPosition = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness;
      float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
      if (distanceToPoint < minDistance) {
        targetOffset = cellOffset;
        minDistance = distanceToPoint;
        targetPosition = pointPosition;
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = minDistance;
  octave.color = hash_float2_to_float3(cellPosition + targetOffset);
  octave.position = voronoi_position(targetPosition + cellPosition);
  return octave;
}

VoronoiOutput voronoi_smooth_f1(VoronoiParams params,
                                           const float2 coord)
{
  float2 cellPosition = floor(coord);
  float2 localPosition = coord - cellPosition;

  float smoothDistance = 0.0f;
  float3 smoothColor = float3(0.0f, 0.0f, 0.0f);
  float2 smoothPosition = float2(0.0f, 0.0f);
  float h = -1.0f;
  for (int j = -2; j <= 2; j++) {
    for (int i = -2; i <= 2; i++) {
      float2 cellOffset = float2(i, j);
      float2 pointPosition = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness;
      float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
      h = h == -1.0f ?
              1.0f :
              smoothstep(0.0f,
                         1.0f,
                         0.5f + 0.5f * (smoothDistance - distanceToPoint) / params.smoothness);
      float correctionFactor = params.smoothness * h * (1.0f - h);
      smoothDistance = lerp(smoothDistance, distanceToPoint, h) - correctionFactor;
      correctionFactor /= 1.0f + 3.0f * params.smoothness;
      float3 cellColor = hash_float2_to_float3(cellPosition + cellOffset);
      smoothColor = lerp(smoothColor, cellColor, h) - correctionFactor;
      smoothPosition = lerp(smoothPosition, pointPosition, h) - correctionFactor;
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = smoothDistance;
  octave.color = smoothColor;
  octave.position = voronoi_position(cellPosition + smoothPosition);
  return octave;
}

VoronoiOutput voronoi_f2(VoronoiParams params, const float2 coord)
{
  float2 cellPosition = floor(coord);
  float2 localPosition = coord - cellPosition;

  float distanceF1 = 3.402823466e+38;
  float distanceF2 = 3.402823466e+38;
  float2 offsetF1 = float2(0.0f, 0.0f);
  float2 positionF1 = float2(0.0f, 0.0f);
  float2 offsetF2 = float2(0.0f, 0.0f);
  float2 positionF2 = float2(0.0f, 0.0f);
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      float2 cellOffset = float2(i, j);
      float2 pointPosition = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness;
      float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
      if (distanceToPoint < distanceF1) {
        distanceF2 = distanceF1;
        distanceF1 = distanceToPoint;
        offsetF2 = offsetF1;
        offsetF1 = cellOffset;
        positionF2 = positionF1;
        positionF1 = pointPosition;
      }
      else if (distanceToPoint < distanceF2) {
        distanceF2 = distanceToPoint;
        offsetF2 = cellOffset;
        positionF2 = pointPosition;
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = distanceF2;
  octave.color = hash_float2_to_float3(cellPosition + offsetF2);
  octave.position = voronoi_position(positionF2 + cellPosition);
  return octave;
}

float voronoi_distance_to_edge(VoronoiParams params,
                                          const float2 coord)
{
  float2 cellPosition = floor(coord);
  float2 localPosition = coord - cellPosition;

  float2 vectorToClosest = float2(0.0f, 0.0f);
  float minDistance = 3.402823466e+38;
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      float2 cellOffset = float2(i, j);
      float2 vectorToPoint = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness -
                             localPosition;
      float distanceToPoint = dot(vectorToPoint, vectorToPoint);
      if (distanceToPoint < minDistance) {
        minDistance = distanceToPoint;
        vectorToClosest = vectorToPoint;
      }
    }
  }

  minDistance = 3.402823466e+38;
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      float2 cellOffset = float2(i, j);
      float2 vectorToPoint = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness -
                             localPosition;
      float2 perpendicularToEdge = vectorToPoint - vectorToClosest;
      if (dot(perpendicularToEdge, perpendicularToEdge) > 0.0001f) {
        float distanceToEdge = dot((vectorToClosest + vectorToPoint) / 2.0f,
                                   normalize(perpendicularToEdge));
        minDistance = min(minDistance, distanceToEdge);
      }
    }
  }

  return minDistance;
}

float voronoi_n_sphere_radius(VoronoiParams params,
                                         const float2 coord)
{
  float2 cellPosition = floor(coord);
  float2 localPosition = coord - cellPosition;

  float2 closestPoint = float2(0.0f, 0.0f);
  float2 closestPointOffset = float2(0.0f, 0.0f);
  float minDistance = 3.402823466e+38;
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      float2 cellOffset = float2(i, j);
      float2 pointPosition = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness;
      float distanceToPoint = distance(pointPosition, localPosition);
      if (distanceToPoint < minDistance) {
        minDistance = distanceToPoint;
        closestPoint = pointPosition;
        closestPointOffset = cellOffset;
      }
    }
  }

  minDistance = 3.402823466e+38;
  float2 closestPointToClosestPoint = float2(0.0f, 0.0f);
  for (int j = -1; j <= 1; j++) {
    for (int i = -1; i <= 1; i++) {
      if (i == 0 && j == 0) {
        continue;
      }
      float2 cellOffset = float2(i, j) + closestPointOffset;
      float2 pointPosition = cellOffset +
                             hash_float2_to_float2(cellPosition + cellOffset) * params.randomness;
      float distanceToPoint = distance(closestPoint, pointPosition);
      if (distanceToPoint < minDistance) {
        minDistance = distanceToPoint;
        closestPointToClosestPoint = pointPosition;
      }
    }
  }

  return distance(closestPointToClosestPoint, closestPoint) / 2.0f;
}

/* **** 3D Voronoi **** */

float4 voronoi_position(const float3 coord)
{
  return float4(coord,0);
}

VoronoiOutput voronoi_f1(VoronoiParams params, const float3 coord)
{
  float3 cellPosition = floor(coord);
  float3 localPosition = coord - cellPosition;

  float minDistance = 3.402823466e+38;
  float3 targetOffset = float3(0.0f, 0.0f, 0.0f);
  float3 targetPosition = float3(0.0f, 0.0f, 0.0f);
  for (int k = -1; k <= 1; k++) {
    for (int j = -1; j <= 1; j++) {
      for (int i = -1; i <= 1; i++) {
        float3 cellOffset = float3(i, j, k);
        float3 pointPosition = cellOffset + hash_float3_to_float3(cellPosition + cellOffset) *
                                                params.randomness;
        float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
        if (distanceToPoint < minDistance) {
          targetOffset = cellOffset;
          minDistance = distanceToPoint;
          targetPosition = pointPosition;
        }
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = minDistance;
  octave.color = hash_float3_to_float3(cellPosition + targetOffset);
  octave.position = voronoi_position(targetPosition + cellPosition);
  return octave;
}

VoronoiOutput voronoi_smooth_f1(VoronoiParams params,
                                           const float3 coord)
{
  float3 cellPosition = floor(coord);
  float3 localPosition = coord - cellPosition;

  float smoothDistance = 0.0f;
  float3 smoothColor = float3(0.0f, 0.0f, 0.0f);
  float3 smoothPosition = float3(0.0f, 0.0f, 0.0f);
  float h = -1.0f;
  for (int k = -2; k <= 2; k++) {
    for (int j = -2; j <= 2; j++) {
      for (int i = -2; i <= 2; i++) {
        float3 cellOffset = float3(i, j, k);
        float3 pointPosition = cellOffset + hash_float3_to_float3(cellPosition + cellOffset) *
                                                params.randomness;
        float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
        h = h == -1.0f ?
                1.0f :
                smoothstep(0.0f,
                           1.0f,
                           0.5f + 0.5f * (smoothDistance - distanceToPoint) / params.smoothness);
        float correctionFactor = params.smoothness * h * (1.0f - h);
        smoothDistance = lerp(smoothDistance, distanceToPoint, h) - correctionFactor;
        correctionFactor /= 1.0f + 3.0f * params.smoothness;
        float3 cellColor = hash_float3_to_float3(cellPosition + cellOffset);
        smoothColor = lerp(smoothColor, cellColor, h) - correctionFactor;
        smoothPosition = lerp(smoothPosition, pointPosition, h) - correctionFactor;
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = smoothDistance;
  octave.color = smoothColor;
  octave.position = voronoi_position(cellPosition + smoothPosition);
  return octave;
}

VoronoiOutput voronoi_f2(VoronoiParams params, const float3 coord)
{
  float3 cellPosition = floor(coord);
  float3 localPosition = coord - cellPosition;

  float distanceF1 = 3.402823466e+38;
  float distanceF2 = 3.402823466e+38;
  float3 offsetF1 = float3(0.0f, 0.0f, 0.0f);
  float3 positionF1 = float3(0.0f, 0.0f, 0.0f);
  float3 offsetF2 = float3(0.0f, 0.0f, 0.0f);
  float3 positionF2 = float3(0.0f, 0.0f, 0.0f);
  for (int k = -1; k <= 1; k++) {
    for (int j = -1; j <= 1; j++) {
      for (int i = -1; i <= 1; i++) {
        float3 cellOffset = float3(i, j, k);
        float3 pointPosition = cellOffset + hash_float3_to_float3(cellPosition + cellOffset) *
                                                params.randomness;
        float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
        if (distanceToPoint < distanceF1) {
          distanceF2 = distanceF1;
          distanceF1 = distanceToPoint;
          offsetF2 = offsetF1;
          offsetF1 = cellOffset;
          positionF2 = positionF1;
          positionF1 = pointPosition;
        }
        else if (distanceToPoint < distanceF2) {
          distanceF2 = distanceToPoint;
          offsetF2 = cellOffset;
          positionF2 = pointPosition;
        }
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = distanceF2;
  octave.color = hash_float3_to_float3(cellPosition + offsetF2);
  octave.position = voronoi_position(positionF2 + cellPosition);
  return octave;
}

float voronoi_distance_to_edge(VoronoiParams params,
                                          const float3 coord)
{
  float3 cellPosition = floor(coord);
  float3 localPosition = coord - cellPosition;

  float3 vectorToClosest = float3(0.0f, 0.0f, 0.0f);
  float minDistance = 3.402823466e+38;
  for (int k = -1; k <= 1; k++) {
    for (int j = -1; j <= 1; j++) {
      for (int i = -1; i <= 1; i++) {
        float3 cellOffset = float3(i, j, k);
        float3 vectorToPoint = cellOffset +
                               hash_float3_to_float3(cellPosition + cellOffset) *
                                   params.randomness -
                               localPosition;
        float distanceToPoint = dot(vectorToPoint, vectorToPoint);
        if (distanceToPoint < minDistance) {
          minDistance = distanceToPoint;
          vectorToClosest = vectorToPoint;
        }
      }
    }
  }

  minDistance = 3.402823466e+38;
  for (int k = -1; k <= 1; k++) {
    for (int j = -1; j <= 1; j++) {
      for (int i = -1; i <= 1; i++) {
        float3 cellOffset = float3(i, j, k);
        float3 vectorToPoint = cellOffset +
                               hash_float3_to_float3(cellPosition + cellOffset) *
                                   params.randomness -
                               localPosition;
        float3 perpendicularToEdge = vectorToPoint - vectorToClosest;
        if (dot(perpendicularToEdge, perpendicularToEdge) > 0.0001f) {
          float distanceToEdge = dot((vectorToClosest + vectorToPoint) / 2.0f,
                                     normalize(perpendicularToEdge));
          minDistance = min(minDistance, distanceToEdge);
        }
      }
    }
  }

  return minDistance;
}

float voronoi_n_sphere_radius(VoronoiParams params,
                                         const float3 coord)
{
  float3 cellPosition = floor(coord);
  float3 localPosition = coord - cellPosition;

  float3 closestPoint = float3(0.0f, 0.0f, 0.0f);
  float3 closestPointOffset = float3(0.0f, 0.0f, 0.0f);
  float minDistance = 3.402823466e+38;
  for (int k = -1; k <= 1; k++) {
    for (int j = -1; j <= 1; j++) {
      for (int i = -1; i <= 1; i++) {
        float3 cellOffset = float3(i, j, k);
        float3 pointPosition = cellOffset + hash_float3_to_float3(cellPosition + cellOffset) *
                                                params.randomness;
        float distanceToPoint = distance(pointPosition, localPosition);
        if (distanceToPoint < minDistance) {
          minDistance = distanceToPoint;
          closestPoint = pointPosition;
          closestPointOffset = cellOffset;
        }
      }
    }
  }

  minDistance = 3.402823466e+38;
  float3 closestPointToClosestPoint = float3(0.0f, 0.0f, 0.0f);
  for (int k = -1; k <= 1; k++) {
    for (int j = -1; j <= 1; j++) {
      for (int i = -1; i <= 1; i++) {
        if (i == 0 && j == 0 && k == 0) {
          continue;
        }
        float3 cellOffset = float3(i, j, k) + closestPointOffset;
        float3 pointPosition = cellOffset + hash_float3_to_float3(cellPosition + cellOffset) *
                                                params.randomness;
        float distanceToPoint = distance(closestPoint, pointPosition);
        if (distanceToPoint < minDistance) {
          minDistance = distanceToPoint;
          closestPointToClosestPoint = pointPosition;
        }
      }
    }
  }

  return distance(closestPointToClosestPoint, closestPoint) / 2.0f;
}

/* **** 4D Voronoi **** */

float4 voronoi_position(const float4 coord)
{
  return coord;
}

VoronoiOutput voronoi_f1(VoronoiParams params, const float4 coord)
{
  float4 cellPosition = floor(coord);
  float4 localPosition = coord - cellPosition;

  float minDistance = 3.402823466e+38;
  float4 targetOffset = float4(0,0,0,0);
  float4 targetPosition = float4(0,0,0,0);
  for (int u = -1; u <= 1; u++) {
    for (int k = -1; k <= 1; k++) {
       for (int j = -1; j <= 1; j++)
      {
        for (int i = -1; i <= 1; i++) {
          float4 cellOffset = float4(i, j, k, u);
          float4 pointPosition = cellOffset + hash_float4_to_float4(cellPosition + cellOffset) *
                                                  params.randomness;
          float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
          if (distanceToPoint < minDistance) {
            targetOffset = cellOffset;
            minDistance = distanceToPoint;
            targetPosition = pointPosition;
          }
        }
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = minDistance;
  octave.color = hash_float4_to_float3(cellPosition + targetOffset);
  octave.position = voronoi_position(targetPosition + cellPosition);
  return octave;
}

VoronoiOutput voronoi_smooth_f1(VoronoiParams params,
                                           const float4 coord)
{
  float4 cellPosition = floor(coord);
  float4 localPosition = coord - cellPosition;

  float smoothDistance = 0.0f;
  float3 smoothColor = float3(0.0f, 0.0f, 0.0f);
  float4 smoothPosition = float4(0,0,0,0);
  float h = -1.0f;
  for (int u = -2; u <= 2; u++) {
    for (int k = -2; k <= 2; k++) {
       for (int j = -2; j <= 2; j++)
      {
        for (int i = -2; i <= 2; i++) {
          float4 cellOffset = float4(i, j, k, u);
          float4 pointPosition = cellOffset + hash_float4_to_float4(cellPosition + cellOffset) *
                                                  params.randomness;
          float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
          h = h == -1.0f ?
                  1.0f :
                  smoothstep(0.0f,
                             1.0f,
                             0.5f + 0.5f * (smoothDistance - distanceToPoint) / params.smoothness);
          float correctionFactor = params.smoothness * h * (1.0f - h);
          smoothDistance = lerp(smoothDistance, distanceToPoint, h) - correctionFactor;
          correctionFactor /= 1.0f + 3.0f * params.smoothness;
          float3 cellColor = hash_float4_to_float3(cellPosition + cellOffset);
          smoothColor = lerp(smoothColor, cellColor, h) - correctionFactor;
          smoothPosition = lerp(smoothPosition, pointPosition, h) - correctionFactor;
        }
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = smoothDistance;
  octave.color = smoothColor;
  octave.position = voronoi_position(cellPosition + smoothPosition);
  return octave;
}

VoronoiOutput voronoi_f2(VoronoiParams params, const float4 coord)
{
  float4 cellPosition = floor(coord);
  float4 localPosition = coord - cellPosition;

  float distanceF1 = 3.402823466e+38;
  float distanceF2 = 3.402823466e+38;
  float4 offsetF1 = float4(0,0,0,0);
  float4 positionF1 = float4(0,0,0,0);
  float4 offsetF2 = float4(0,0,0,0);
  float4 positionF2 = float4(0,0,0,0);
  for (int u = -1; u <= 1; u++) {
    for (int k = -1; k <= 1; k++) {
       for (int j = -1; j <= 1; j++)
      {
        for (int i = -1; i <= 1; i++) {
          float4 cellOffset = float4(i, j, k, u);
          float4 pointPosition = cellOffset + hash_float4_to_float4(cellPosition + cellOffset) *
                                                  params.randomness;
          float distanceToPoint = voronoi_distance(pointPosition, localPosition, params);
          if (distanceToPoint < distanceF1) {
            distanceF2 = distanceF1;
            distanceF1 = distanceToPoint;
            offsetF2 = offsetF1;
            offsetF1 = cellOffset;
            positionF2 = positionF1;
            positionF1 = pointPosition;
          }
          else if (distanceToPoint < distanceF2) {
            distanceF2 = distanceToPoint;
            offsetF2 = cellOffset;
            positionF2 = pointPosition;
          }
        }
      }
    }
  }

  VoronoiOutput octave=(VoronoiOutput)0;
  octave.distance = distanceF2;
  octave.color = hash_float4_to_float3(cellPosition + offsetF2);
  octave.position = voronoi_position(positionF2 + cellPosition);
  return octave;
}

float voronoi_distance_to_edge(VoronoiParams params,
                                          const float4 coord)
{
  float4 cellPosition = floor(coord);
  float4 localPosition = coord - cellPosition;

  float4 vectorToClosest = float4(0,0,0,0);
  float minDistance = 3.402823466e+38;
  for (int u = -1; u <= 1; u++) {
    for (int k = -1; k <= 1; k++) {
       for (int j = -1; j <= 1; j++)
      {
        for (int i = -1; i <= 1; i++) {
          float4 cellOffset = float4(i, j, k, u);
          float4 vectorToPoint = cellOffset +
                                 hash_float4_to_float4(cellPosition + cellOffset) *
                                     params.randomness -
                                 localPosition;
          float distanceToPoint = dot(vectorToPoint, vectorToPoint);
          if (distanceToPoint < minDistance) {
            minDistance = distanceToPoint;
            vectorToClosest = vectorToPoint;
          }
        }
      }
    }
  }

  minDistance = 3.402823466e+38;
  for (int u = -1; u <= 1; u++) {
    for (int k = -1; k <= 1; k++) {
       for (int j = -1; j <= 1; j++)
      {
        for (int i = -1; i <= 1; i++) {
          float4 cellOffset = float4(i, j, k, u);
          float4 vectorToPoint = cellOffset +
                                 hash_float4_to_float4(cellPosition + cellOffset) *
                                     params.randomness -
                                 localPosition;
          float4 perpendicularToEdge = vectorToPoint - vectorToClosest;
          if (dot(perpendicularToEdge, perpendicularToEdge) > 0.0001f) {
            float distanceToEdge = dot((vectorToClosest + vectorToPoint) / 2.0f,
                                       normalize(perpendicularToEdge));
            minDistance = min(minDistance, distanceToEdge);
          }
        }
      }
    }
  }

  return minDistance;
}

float voronoi_n_sphere_radius(VoronoiParams params,
                                         const float4 coord)
{
  float4 cellPosition = floor(coord);
  float4 localPosition = coord - cellPosition;

  float4 closestPoint = float4(0,0,0,0);
  float4 closestPointOffset = float4(0,0,0,0);
  float minDistance = 3.402823466e+38;
  for (int u = -1; u <= 1; u++) {
    for (int k = -1; k <= 1; k++) {
       for (int j = -1; j <= 1; j++)
      {
        for (int i = -1; i <= 1; i++) {
          float4 cellOffset = float4(i, j, k, u);
          float4 pointPosition = cellOffset + hash_float4_to_float4(cellPosition + cellOffset) *
                                                  params.randomness;
          float distanceToPoint = distance(pointPosition, localPosition);
          if (distanceToPoint < minDistance) {
            minDistance = distanceToPoint;
            closestPoint = pointPosition;
            closestPointOffset = cellOffset;
          }
        }
      }
    }
  }

  minDistance = 3.402823466e+38;
  float4 closestPointToClosestPoint = float4(0,0,0,0);
  for (int u = -1; u <= 1; u++) {
    for (int k = -1; k <= 1; k++) {
       for (int j = -1; j <= 1; j++)
      {
        for (int i = -1; i <= 1; i++) {
          if (i == 0 && j == 0 && k == 0 && u == 0) {
            continue;
          }
          float4 cellOffset = float4(i, j, k, u) + closestPointOffset;
          float4 pointPosition = cellOffset + hash_float4_to_float4(cellPosition + cellOffset) *
                                                  params.randomness;
          float distanceToPoint = distance(closestPoint, pointPosition);
          if (distanceToPoint < minDistance) {
            minDistance = distanceToPoint;
            closestPointToClosestPoint = pointPosition;
          }
        }
      }
    }
  }

  return distance(closestPointToClosestPoint, closestPoint) / 2.0f;
}

/* **** Fractal Voronoi **** */

/* The fractalization logic is the same as for fBM Noise, except that some additions are replaced
 * by lerps. */

VoronoiOutput fractal_voronoi_x_fx(VoronoiParams params,
                                              const float coord)
{
  float amplitude = 1.0f;
  float max_amplitude = 0.0f;
  float scale = 1.0f;

  VoronoiOutput output=(VoronoiOutput)0;
  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    VoronoiOutput octave=(VoronoiOutput)0; if(params.feature==1)octave=voronoi_f2(params,coord*scale);else if(params.feature==2&&params.smoothness!=0)octave=voronoi_smooth_f1(params,coord*scale);else octave=voronoi_f1(params,coord*scale);

    if (zero_input) {
      max_amplitude = 1.0f;
      output = octave;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude += amplitude;
      output.distance += octave.distance * amplitude;
      output.color += octave.color * amplitude;
      output.position = lerp(output.position, octave.position / scale, amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        max_amplitude = lerp(max_amplitude, max_amplitude + amplitude, remainder);
        output.distance = lerp(
            output.distance, output.distance + octave.distance * amplitude, remainder);
        output.color = lerp(output.color, output.color + octave.color * amplitude, remainder);
        output.position = lerp(
            output.position, lerp(output.position, octave.position / scale, amplitude), remainder);
      }
    }
  }

  if (params.normalize) {
    output.distance /= max_amplitude * params.max_distance;
    output.color /= max_amplitude;
  }

  output.position = BU_Div(output.position, params.scale);

  return output;
}

VoronoiOutput fractal_voronoi_x_fx(VoronoiParams params,
                                              const float2 coord)
{
  float amplitude = 1.0f;
  float max_amplitude = 0.0f;
  float scale = 1.0f;

  VoronoiOutput output=(VoronoiOutput)0;
  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    VoronoiOutput octave=(VoronoiOutput)0; if(params.feature==1)octave=voronoi_f2(params,coord*scale);else if(params.feature==2&&params.smoothness!=0)octave=voronoi_smooth_f1(params,coord*scale);else octave=voronoi_f1(params,coord*scale);

    if (zero_input) {
      max_amplitude = 1.0f;
      output = octave;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude += amplitude;
      output.distance += octave.distance * amplitude;
      output.color += octave.color * amplitude;
      output.position = lerp(output.position, octave.position / scale, amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        max_amplitude = lerp(max_amplitude, max_amplitude + amplitude, remainder);
        output.distance = lerp(
            output.distance, output.distance + octave.distance * amplitude, remainder);
        output.color = lerp(output.color, output.color + octave.color * amplitude, remainder);
        output.position = lerp(
            output.position, lerp(output.position, octave.position / scale, amplitude), remainder);
      }
    }
  }

  if (params.normalize) {
    output.distance /= max_amplitude * params.max_distance;
    output.color /= max_amplitude;
  }

  output.position = BU_Div(output.position, params.scale);

  return output;
}

VoronoiOutput fractal_voronoi_x_fx(VoronoiParams params,
                                              const float3 coord)
{
  float amplitude = 1.0f;
  float max_amplitude = 0.0f;
  float scale = 1.0f;

  VoronoiOutput output=(VoronoiOutput)0;
  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    VoronoiOutput octave=(VoronoiOutput)0; if(params.feature==1)octave=voronoi_f2(params,coord*scale);else if(params.feature==2&&params.smoothness!=0)octave=voronoi_smooth_f1(params,coord*scale);else octave=voronoi_f1(params,coord*scale);

    if (zero_input) {
      max_amplitude = 1.0f;
      output = octave;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude += amplitude;
      output.distance += octave.distance * amplitude;
      output.color += octave.color * amplitude;
      output.position = lerp(output.position, octave.position / scale, amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        max_amplitude = lerp(max_amplitude, max_amplitude + amplitude, remainder);
        output.distance = lerp(
            output.distance, output.distance + octave.distance * amplitude, remainder);
        output.color = lerp(output.color, output.color + octave.color * amplitude, remainder);
        output.position = lerp(
            output.position, lerp(output.position, octave.position / scale, amplitude), remainder);
      }
    }
  }

  if (params.normalize) {
    output.distance /= max_amplitude * params.max_distance;
    output.color /= max_amplitude;
  }

  output.position = BU_Div(output.position, params.scale);

  return output;
}

VoronoiOutput fractal_voronoi_x_fx(VoronoiParams params,
                                              const float4 coord)
{
  float amplitude = 1.0f;
  float max_amplitude = 0.0f;
  float scale = 1.0f;

  VoronoiOutput output=(VoronoiOutput)0;
  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    VoronoiOutput octave=(VoronoiOutput)0; if(params.feature==1)octave=voronoi_f2(params,coord*scale);else if(params.feature==2&&params.smoothness!=0)octave=voronoi_smooth_f1(params,coord*scale);else octave=voronoi_f1(params,coord*scale);

    if (zero_input) {
      max_amplitude = 1.0f;
      output = octave;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude += amplitude;
      output.distance += octave.distance * amplitude;
      output.color += octave.color * amplitude;
      output.position = lerp(output.position, octave.position / scale, amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        max_amplitude = lerp(max_amplitude, max_amplitude + amplitude, remainder);
        output.distance = lerp(
            output.distance, output.distance + octave.distance * amplitude, remainder);
        output.color = lerp(output.color, output.color + octave.color * amplitude, remainder);
        output.position = lerp(
            output.position, lerp(output.position, octave.position / scale, amplitude), remainder);
      }
    }
  }

  if (params.normalize) {
    output.distance /= max_amplitude * params.max_distance;
    output.color /= max_amplitude;
  }

  output.position = BU_Div(output.position, params.scale);

  return output;
}

/* The fractalization logic is the same as for fBM Noise, except that some additions are replaced
 * by lerps. */

float fractal_voronoi_distance_to_edge(VoronoiParams params,
                                                  const float coord)
{
  float amplitude = 1.0f;
  float max_amplitude = params.max_distance;
  float scale = 1.0f;
  float distance = 8.0f;

  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    const float octave_distance = voronoi_distance_to_edge(params, coord * scale);

    if (zero_input) {
      distance = octave_distance;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
      distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        float lerp_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
        max_amplitude = lerp(max_amplitude, lerp_amplitude, remainder);
        float lerp_distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
        distance = lerp(distance, min(distance, lerp_distance), remainder);
      }
    }
  }

  if (params.normalize) {
    distance /= max_amplitude;
  }

  return distance;
}

float fractal_voronoi_distance_to_edge(VoronoiParams params,
                                                  const float2 coord)
{
  float amplitude = 1.0f;
  float max_amplitude = params.max_distance;
  float scale = 1.0f;
  float distance = 8.0f;

  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    const float octave_distance = voronoi_distance_to_edge(params, coord * scale);

    if (zero_input) {
      distance = octave_distance;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
      distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        float lerp_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
        max_amplitude = lerp(max_amplitude, lerp_amplitude, remainder);
        float lerp_distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
        distance = lerp(distance, min(distance, lerp_distance), remainder);
      }
    }
  }

  if (params.normalize) {
    distance /= max_amplitude;
  }

  return distance;
}

float fractal_voronoi_distance_to_edge(VoronoiParams params,
                                                  const float3 coord)
{
  float amplitude = 1.0f;
  float max_amplitude = params.max_distance;
  float scale = 1.0f;
  float distance = 8.0f;

  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    const float octave_distance = voronoi_distance_to_edge(params, coord * scale);

    if (zero_input) {
      distance = octave_distance;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
      distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        float lerp_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
        max_amplitude = lerp(max_amplitude, lerp_amplitude, remainder);
        float lerp_distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
        distance = lerp(distance, min(distance, lerp_distance), remainder);
      }
    }
  }

  if (params.normalize) {
    distance /= max_amplitude;
  }

  return distance;
}

float fractal_voronoi_distance_to_edge(VoronoiParams params,
                                                  const float4 coord)
{
  float amplitude = 1.0f;
  float max_amplitude = params.max_distance;
  float scale = 1.0f;
  float distance = 8.0f;

  const bool zero_input = params.detail == 0.0f || params.roughness == 0.0f;

  for (int i = 0; i <= ceil(params.detail); ++i) {
    const float octave_distance = voronoi_distance_to_edge(params, coord * scale);

    if (zero_input) {
      distance = octave_distance;
      break;
    }
    else if (i <= params.detail) {
      max_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
      distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
      scale *= params.lacunarity;
      amplitude *= params.roughness;
    }
    else {
      float remainder = params.detail - floor(params.detail);
      if (remainder != 0.0f) {
        float lerp_amplitude = lerp(max_amplitude, params.max_distance / scale, amplitude);
        max_amplitude = lerp(max_amplitude, lerp_amplitude, remainder);
        float lerp_distance = lerp(distance, min(distance, octave_distance / scale), amplitude);
        distance = lerp(distance, min(distance, lerp_distance), remainder);
      }
    }
  }

  if (params.normalize) {
    distance /= max_amplitude;
  }

  return distance;
}

struct BU_VoronoiResult {float Distance;float3 Color;float3 Position;float W;float Radius;};
BU_VoronoiResult BU_Voronoi(float3 p,float w,float scale,float detail,float roughness,float lacunarity,float smoothness,float exponent,float randomness,int dims,int metric,int feature,bool normalized)
{
    VoronoiParams params=(VoronoiParams)0;params.scale=scale;params.detail=clamp(detail,0,15);params.roughness=saturate(roughness);params.lacunarity=lacunarity;params.smoothness=clamp(smoothness*.5,0,.5);params.exponent=exponent;params.randomness=saturate(randomness);params.feature=feature;params.metric=metric;params.normalize=normalized;
    p*=scale;w*=scale;float m=.5+.5*params.randomness;
    BU_VoronoiResult result=(BU_VoronoiResult)0;
    if(feature==3)
    {
        params.max_distance=m;
        if(dims==0)result.Distance=fractal_voronoi_distance_to_edge(params,w);
        if(dims==1)result.Distance=fractal_voronoi_distance_to_edge(params,p.xy);
        if(dims==2)result.Distance=fractal_voronoi_distance_to_edge(params,p);
        if(dims==3)result.Distance=fractal_voronoi_distance_to_edge(params,float4(p,w));
        return result;
    }
    if(feature==4)
    {
        if(dims==0)result.Radius=voronoi_n_sphere_radius(params,w);
        if(dims==1)result.Radius=voronoi_n_sphere_radius(params,p.xy);
        if(dims==2)result.Radius=voronoi_n_sphere_radius(params,p);
        if(dims==3)result.Radius=voronoi_n_sphere_radius(params,float4(p,w));
        result.Radius=BU_Div(result.Radius,scale);return result;
    }
    VoronoiOutput o=(VoronoiOutput)0;
    if(dims==0){params.max_distance=m*(feature==1?2:1);o=fractal_voronoi_x_fx(params,w);}
    if(dims==1){params.max_distance=voronoi_distance(float2(0,0),m.xx,params)*(feature==1?2:1);o=fractal_voronoi_x_fx(params,p.xy);}
    if(dims==2){params.max_distance=voronoi_distance(float3(0,0,0),m.xxx,params)*(feature==1?2:1);o=fractal_voronoi_x_fx(params,p);}
    if(dims==3){params.max_distance=voronoi_distance(float4(0,0,0,0),m.xxxx,params)*(feature==1?2:1);o=fractal_voronoi_x_fx(params,float4(p,w));}
    result.Distance=o.distance;result.Color=o.color;result.Position=o.position.xyz;result.W=o.position.w;return result;
}
#endif
