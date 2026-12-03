// Copyright (c) Wojciech Figat. All rights reserved.
#ifndef FLAX_BLENDER_UTILITIES_RUNTIME
#define FLAX_BLENDER_UTILITIES_RUNTIME

uint BU2_Magnitude(int v)
{
    return v < 0 ? 0u - asuint(v) : asuint(v);
}

// Integer arithmetic uses unsigned intermediates to define wrapping at 32 bits.
int BU2_Integer(int op, int a, int b, int c)
{
    uint x = BU2_Magnitude(a), y = BU2_Magnitude(b);
    bool negative = (a < 0) != (b < 0);
    uint quotient = y != 0u ? x / max(y, 1u) : 0u;
    uint remainder = y != 0u ? x % max(y, 1u) : 0u;
    int q = asint(negative ? 0u - quotient : quotient);
    switch (op)
    {
    case 0: return asint(asuint(a) + asuint(b));
    case 1: return asint(asuint(a) - asuint(b));
    case 2: return asint(asuint(a) * asuint(b));
    case 3: return q;
    case 4: return asint(asuint(a) * asuint(b) + asuint(c));
    case 5: return asint(x);
    case 6: return asint(0u - asuint(a));
    case 7:
    {
        if (b < 0) return a == 1 ? 1 : a == -1 ? ((b & 1) != 0 ? -1 : 1) : 0;
        uint product = 1u, base = asuint(a), exponent = asuint(b);
        [loop] while (exponent != 0u)
        {
            if ((exponent & 1u) != 0u) product *= base;
            exponent >>= 1u;
            base *= base;
        }
        return asint(product);
    }
    case 8: return min(a, b);
    case 9: return max(a, b);
    case 10: return a > 0 ? 1 : a < 0 ? -1 : 0;
    case 11:
        if (y != 0u && remainder >= y - remainder) quotient++;
        return asint(negative ? 0u - quotient : quotient);
    case 12: return y != 0u && negative && remainder != 0u ? asint(asuint(q) - 1u) : q;
    case 13: return y != 0u && !negative && remainder != 0u ? asint(asuint(q) + 1u) : q;
    case 14:
    {
        int r = asint(a < 0 ? 0u - remainder : remainder);
        return y != 0u && remainder != 0u && negative ? asint(asuint(r) + asuint(b)) : r;
    }
    case 15: return asint(a < 0 ? 0u - remainder : remainder);
    case 16:
    case 17:
    {
        uint initialX = x, initialY = y;
        [loop] while (y != 0u)
        {
            uint next = x % y;
            x = y;
            y = next;
        }
        if (op == 16) return asint(x);
        return x != 0u ? asint((initialX / x) * initialY) : 0;
    }
    }
    return 0;
}
#endif
