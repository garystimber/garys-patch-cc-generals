/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// TheSuperHackers @feature 2026-12-22 The D3DX8 functions that the game uses, for targets without the 32-bit d3dx8.lib.
//
// Only the uses of this game are covered: 2D box and triangle filtering, format conversion between the uncompressed
// formats, and decoding of DXT. Writing DXT is limited to copies of whole surfaces in the same format.

#include <d3dx8.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

// ---------------------------------------------------------------------------------------------------------------------
// Math. Row vectors, like in all of D3DX.
// ---------------------------------------------------------------------------------------------------------------------

extern "C" D3DXVECTOR4 *WINAPI D3DXVec4Transform(D3DXVECTOR4 *out, CONST D3DXVECTOR4 *v, CONST D3DXMATRIX *m)
{
	const D3DXVECTOR4 s = *v;
	out->x = s.x * m->_11 + s.y * m->_21 + s.z * m->_31 + s.w * m->_41;
	out->y = s.x * m->_12 + s.y * m->_22 + s.z * m->_32 + s.w * m->_42;
	out->z = s.x * m->_13 + s.y * m->_23 + s.z * m->_33 + s.w * m->_43;
	out->w = s.x * m->_14 + s.y * m->_24 + s.z * m->_34 + s.w * m->_44;
	return out;
}

extern "C" D3DXMATRIX *WINAPI D3DXMatrixMultiply(D3DXMATRIX *out, CONST D3DXMATRIX *a, CONST D3DXMATRIX *b)
{
	D3DXMATRIX result;
	for (int row = 0; row < 4; ++row)
		for (int col = 0; col < 4; ++col)
			result.m[row][col] = a->m[row][0] * b->m[0][col] + a->m[row][1] * b->m[1][col] +
				a->m[row][2] * b->m[2][col] + a->m[row][3] * b->m[3][col];
	*out = result;
	return out;
}

extern "C" D3DXMATRIX *WINAPI D3DXMatrixTranspose(D3DXMATRIX *out, CONST D3DXMATRIX *m)
{
	D3DXMATRIX result;
	for (int row = 0; row < 4; ++row)
		for (int col = 0; col < 4; ++col)
			result.m[row][col] = m->m[col][row];
	*out = result;
	return out;
}

extern "C" D3DXMATRIX *WINAPI D3DXMatrixScaling(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z)
{
	memset(out, 0, sizeof(*out));
	out->_11 = x;
	out->_22 = y;
	out->_33 = z;
	out->_44 = 1.0f;
	return out;
}

extern "C" D3DXMATRIX *WINAPI D3DXMatrixTranslation(D3DXMATRIX *out, FLOAT x, FLOAT y, FLOAT z)
{
	D3DXMatrixScaling(out, 1.0f, 1.0f, 1.0f);
	out->_41 = x;
	out->_42 = y;
	out->_43 = z;
	return out;
}

// Returns null and leaves the output alone when the matrix has no inverse.
extern "C" D3DXMATRIX *WINAPI D3DXMatrixInverse(D3DXMATRIX *out, FLOAT *determinant, CONST D3DXMATRIX *m)
{
	const FLOAT (*a)[4] = m->m;
	const double s0 = double(a[0][0]) * a[1][1] - double(a[1][0]) * a[0][1];
	const double s1 = double(a[0][0]) * a[1][2] - double(a[1][0]) * a[0][2];
	const double s2 = double(a[0][0]) * a[1][3] - double(a[1][0]) * a[0][3];
	const double s3 = double(a[0][1]) * a[1][2] - double(a[1][1]) * a[0][2];
	const double s4 = double(a[0][1]) * a[1][3] - double(a[1][1]) * a[0][3];
	const double s5 = double(a[0][2]) * a[1][3] - double(a[1][2]) * a[0][3];
	const double c0 = double(a[2][0]) * a[3][1] - double(a[3][0]) * a[2][1];
	const double c1 = double(a[2][0]) * a[3][2] - double(a[3][0]) * a[2][2];
	const double c2 = double(a[2][0]) * a[3][3] - double(a[3][0]) * a[2][3];
	const double c3 = double(a[2][1]) * a[3][2] - double(a[3][1]) * a[2][2];
	const double c4 = double(a[2][1]) * a[3][3] - double(a[3][1]) * a[2][3];
	const double c5 = double(a[2][2]) * a[3][3] - double(a[3][2]) * a[2][3];

	const double det = s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
	if (determinant)
		*determinant = static_cast<FLOAT>(det);
	if (det == 0.0)
		return nullptr;

	const double inv = 1.0 / det;
	D3DXMATRIX r;
	r.m[0][0] = static_cast<FLOAT>(( a[1][1] * c5 - a[1][2] * c4 + a[1][3] * c3) * inv);
	r.m[0][1] = static_cast<FLOAT>((-a[0][1] * c5 + a[0][2] * c4 - a[0][3] * c3) * inv);
	r.m[0][2] = static_cast<FLOAT>(( a[3][1] * s5 - a[3][2] * s4 + a[3][3] * s3) * inv);
	r.m[0][3] = static_cast<FLOAT>((-a[2][1] * s5 + a[2][2] * s4 - a[2][3] * s3) * inv);
	r.m[1][0] = static_cast<FLOAT>((-a[1][0] * c5 + a[1][2] * c2 - a[1][3] * c1) * inv);
	r.m[1][1] = static_cast<FLOAT>(( a[0][0] * c5 - a[0][2] * c2 + a[0][3] * c1) * inv);
	r.m[1][2] = static_cast<FLOAT>((-a[3][0] * s5 + a[3][2] * s2 - a[3][3] * s1) * inv);
	r.m[1][3] = static_cast<FLOAT>(( a[2][0] * s5 - a[2][2] * s2 + a[2][3] * s1) * inv);
	r.m[2][0] = static_cast<FLOAT>(( a[1][0] * c4 - a[1][1] * c2 + a[1][3] * c0) * inv);
	r.m[2][1] = static_cast<FLOAT>((-a[0][0] * c4 + a[0][1] * c2 - a[0][3] * c0) * inv);
	r.m[2][2] = static_cast<FLOAT>(( a[3][0] * s4 - a[3][1] * s2 + a[3][3] * s0) * inv);
	r.m[2][3] = static_cast<FLOAT>((-a[2][0] * s4 + a[2][1] * s2 - a[2][3] * s0) * inv);
	r.m[3][0] = static_cast<FLOAT>((-a[1][0] * c3 + a[1][1] * c1 - a[1][2] * c0) * inv);
	r.m[3][1] = static_cast<FLOAT>(( a[0][0] * c3 - a[0][1] * c1 + a[0][2] * c0) * inv);
	r.m[3][2] = static_cast<FLOAT>((-a[3][0] * s3 + a[3][1] * s1 - a[3][2] * s0) * inv);
	r.m[3][3] = static_cast<FLOAT>(( a[2][0] * s3 - a[2][1] * s1 + a[2][2] * s0) * inv);
	*out = r;
	return out;
}

// ---------------------------------------------------------------------------------------------------------------------
// Pixels
// ---------------------------------------------------------------------------------------------------------------------

namespace
{

struct Pixel
{
	uint8_t b, g, r, a;
};

struct Image
{
	int width = 0;
	int height = 0;
	std::vector<Pixel> pixels;

	void resize(int w, int h)
	{
		width = w;
		height = h;
		pixels.resize(static_cast<size_t>(w) * h);
	}
	Pixel *row(int y) { return &pixels[static_cast<size_t>(y) * width]; }
	const Pixel *row(int y) const { return &pixels[static_cast<size_t>(y) * width]; }
};

bool isDxt(D3DFORMAT format)
{
	return format == D3DFMT_DXT1 || format == D3DFMT_DXT2 || format == D3DFMT_DXT3 || format == D3DFMT_DXT4 || format == D3DFMT_DXT5;
}

// 0 for the formats that are not handled here.
int bytesPerPixel(D3DFORMAT format)
{
	switch (format)
	{
	case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: return 4;
	case D3DFMT_R8G8B8: return 3;
	case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_X4R4G4B4: case D3DFMT_A8L8: return 2;
	case D3DFMT_A8: case D3DFMT_L8: case D3DFMT_A4L4: return 1;
	default: return 0;
	}
}

uint8_t expand(unsigned value, int bits)
{
	const unsigned max = (1u << bits) - 1u;
	return static_cast<uint8_t>((value * 255u + max / 2u) / max);
}

unsigned reduce(uint8_t value, int bits)
{
	const unsigned max = (1u << bits) - 1u;
	return (value * max + 127u) / 255u;
}

uint8_t luminance(const Pixel &p)
{
	return static_cast<uint8_t>((p.r * 2125u + p.g * 7154u + p.b * 721u + 5000u) / 10000u);
}

Pixel makePixel(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	Pixel p;
	p.r = r;
	p.g = g;
	p.b = b;
	p.a = a;
	return p;
}

Pixel from565(unsigned v)
{
	return makePixel(expand(v >> 11, 5), expand((v >> 5) & 63u, 6), expand(v & 31u, 5), 255);
}

Pixel readPixel(const uint8_t *src, D3DFORMAT format)
{
	uint16_t v = 0;
	if (bytesPerPixel(format) == 2)
		memcpy(&v, src, 2);

	switch (format)
	{
	case D3DFMT_A8R8G8B8: return makePixel(src[2], src[1], src[0], src[3]);
	case D3DFMT_X8R8G8B8:
	case D3DFMT_R8G8B8:   return makePixel(src[2], src[1], src[0], 255);
	case D3DFMT_R5G6B5:   return from565(v);
	case D3DFMT_X1R5G5B5: return makePixel(expand((v >> 10) & 31u, 5), expand((v >> 5) & 31u, 5), expand(v & 31u, 5), 255);
	case D3DFMT_A1R5G5B5: return makePixel(expand((v >> 10) & 31u, 5), expand((v >> 5) & 31u, 5), expand(v & 31u, 5), (v & 0x8000u) ? 255 : 0);
	case D3DFMT_X4R4G4B4: return makePixel(expand((v >> 8) & 15u, 4), expand((v >> 4) & 15u, 4), expand(v & 15u, 4), 255);
	case D3DFMT_A4R4G4B4: return makePixel(expand((v >> 8) & 15u, 4), expand((v >> 4) & 15u, 4), expand(v & 15u, 4), expand(v >> 12, 4));
	case D3DFMT_A8L8:     return makePixel(src[0], src[0], src[0], src[1]);
	case D3DFMT_A8:       return makePixel(0, 0, 0, src[0]);
	case D3DFMT_L8:       return makePixel(src[0], src[0], src[0], 255);
	case D3DFMT_A4L4:     return makePixel(expand(src[0] & 15u, 4), expand(src[0] & 15u, 4), expand(src[0] & 15u, 4), expand(src[0] >> 4, 4));
	default:              return makePixel(0, 0, 0, 255);
	}
}

void writePixel(uint8_t *dst, D3DFORMAT format, const Pixel &p)
{
	unsigned v = 0;
	switch (format)
	{
	case D3DFMT_A8R8G8B8: dst[0] = p.b; dst[1] = p.g; dst[2] = p.r; dst[3] = p.a; return;
	case D3DFMT_X8R8G8B8: dst[0] = p.b; dst[1] = p.g; dst[2] = p.r; dst[3] = 255; return;
	case D3DFMT_R8G8B8:   dst[0] = p.b; dst[1] = p.g; dst[2] = p.r; return;
	case D3DFMT_A8L8:     dst[0] = luminance(p); dst[1] = p.a; return;
	case D3DFMT_A8:       dst[0] = p.a; return;
	case D3DFMT_L8:       dst[0] = luminance(p); return;
	case D3DFMT_A4L4:     dst[0] = static_cast<uint8_t>((reduce(p.a, 4) << 4) | reduce(luminance(p), 4)); return;
	case D3DFMT_R5G6B5:   v = (reduce(p.r, 5) << 11) | (reduce(p.g, 6) << 5) | reduce(p.b, 5); break;
	case D3DFMT_X1R5G5B5: v = 0x8000u | (reduce(p.r, 5) << 10) | (reduce(p.g, 5) << 5) | reduce(p.b, 5); break;
	case D3DFMT_A1R5G5B5: v = (p.a >= 128 ? 0x8000u : 0u) | (reduce(p.r, 5) << 10) | (reduce(p.g, 5) << 5) | reduce(p.b, 5); break;
	case D3DFMT_X4R4G4B4: v = 0xF000u | (reduce(p.r, 4) << 8) | (reduce(p.g, 4) << 4) | reduce(p.b, 4); break;
	case D3DFMT_A4R4G4B4: v = (reduce(p.a, 4) << 12) | (reduce(p.r, 4) << 8) | (reduce(p.g, 4) << 4) | reduce(p.b, 4); break;
	default: return;
	}
	const uint16_t v16 = static_cast<uint16_t>(v);
	memcpy(dst, &v16, 2);
}

Pixel mix(const Pixel &a, const Pixel &b, unsigned wa, unsigned wb)
{
	const unsigned sum = wa + wb;
	return makePixel(static_cast<uint8_t>((a.r * wa + b.r * wb) / sum), static_cast<uint8_t>((a.g * wa + b.g * wb) / sum),
		static_cast<uint8_t>((a.b * wa + b.b * wb) / sum), 255);
}

void decodeDxtBlock(const uint8_t *src, D3DFORMAT format, Pixel out[16])
{
	const bool dxt1 = (format == D3DFMT_DXT1);
	const uint8_t *color = dxt1 ? src : src + 8;
	uint16_t c0, c1;
	uint32_t bits;
	memcpy(&c0, color, 2);
	memcpy(&c1, color + 2, 2);
	memcpy(&bits, color + 4, 4);

	Pixel table[4];
	table[0] = from565(c0);
	table[1] = from565(c1);
	if (!dxt1 || c0 > c1)
	{
		table[2] = mix(table[0], table[1], 2, 1);
		table[3] = mix(table[0], table[1], 1, 2);
	}
	else
	{
		table[2] = mix(table[0], table[1], 1, 1);
		table[3] = makePixel(0, 0, 0, 0);
	}
	for (int i = 0; i < 16; ++i)
		out[i] = table[(bits >> (i * 2)) & 3u];

	if (format == D3DFMT_DXT2 || format == D3DFMT_DXT3)
	{
		for (int i = 0; i < 16; ++i)
			out[i].a = expand((src[i / 2] >> ((i & 1) * 4)) & 15u, 4);
	}
	else if (!dxt1)
	{
		unsigned alpha[8] = { src[0], src[1] };
		if (alpha[0] > alpha[1])
		{
			for (unsigned i = 1; i < 7; ++i)
				alpha[i + 1] = ((7u - i) * alpha[0] + i * alpha[1]) / 7u;
		}
		else
		{
			for (unsigned i = 1; i < 5; ++i)
				alpha[i + 1] = ((5u - i) * alpha[0] + i * alpha[1]) / 5u;
			alpha[6] = 0;
			alpha[7] = 255;
		}
		uint64_t indices = 0;
		memcpy(&indices, src + 2, 6);
		for (int i = 0; i < 16; ++i)
			out[i].a = static_cast<uint8_t>(alpha[(indices >> (i * 3)) & 7u]);
	}
}

HRESULT readSurface(IDirect3DSurface8 *surface, const RECT &rect, D3DFORMAT format, Image &out)
{
	const bool dxt = isDxt(format);
	const int bpp = bytesPerPixel(format);
	if (!dxt && bpp == 0)
		return D3DERR_INVALIDCALL;

	// DXT can only be locked in whole blocks, so lock everything.
	D3DLOCKED_RECT locked;
	const HRESULT hr = surface->LockRect(&locked, dxt ? nullptr : &rect, D3DLOCK_READONLY);
	if (FAILED(hr))
		return hr;

	out.resize(rect.right - rect.left, rect.bottom - rect.top);
	const uint8_t *bits = static_cast<const uint8_t *>(locked.pBits);
	if (dxt)
	{
		const int blockSize = (format == D3DFMT_DXT1) ? 8 : 16;
		for (int by = rect.top / 4; by * 4 < rect.bottom; ++by)
		{
			for (int bx = rect.left / 4; bx * 4 < rect.right; ++bx)
			{
				Pixel block[16];
				decodeDxtBlock(bits + static_cast<ptrdiff_t>(by) * locked.Pitch + bx * blockSize, format, block);
				for (int i = 0; i < 16; ++i)
				{
					const int x = bx * 4 + (i & 3) - rect.left;
					const int y = by * 4 + (i >> 2) - rect.top;
					if (x >= 0 && y >= 0 && x < out.width && y < out.height)
						out.row(y)[x] = block[i];
				}
			}
		}
	}
	else
	{
		for (int y = 0; y < out.height; ++y)
		{
			const uint8_t *src = bits + static_cast<ptrdiff_t>(y) * locked.Pitch;
			Pixel *dst = out.row(y);
			for (int x = 0; x < out.width; ++x, src += bpp)
				dst[x] = readPixel(src, format);
		}
	}
	return surface->UnlockRect();
}

HRESULT writeSurface(IDirect3DSurface8 *surface, const RECT &rect, D3DFORMAT format, const Image &image)
{
	const int bpp = bytesPerPixel(format);
	if (bpp == 0)
		return D3DERR_INVALIDCALL;

	D3DLOCKED_RECT locked;
	const HRESULT hr = surface->LockRect(&locked, &rect, 0);
	if (FAILED(hr))
		return hr;
	for (int y = 0; y < image.height; ++y)
	{
		uint8_t *dst = static_cast<uint8_t *>(locked.pBits) + static_cast<ptrdiff_t>(y) * locked.Pitch;
		const Pixel *src = image.row(y);
		for (int x = 0; x < image.width; ++x, dst += bpp)
			writePixel(dst, format, src[x]);
	}
	return surface->UnlockRect();
}

// One axis of the triangle filter: which source pixels make up a target pixel. Like D3DX, it averages the bilinear
// interpolation of the source over the area of the target pixel, and wraps around at the edges.
struct Contribution
{
	std::vector<int> pixels;
	std::vector<double> weights;
};

// Integral of the unit triangle around zero, from minus infinity to x.
double triangleIntegral(double x)
{
	if (x <= -1.0)
		return 0.0;
	if (x >= 1.0)
		return 1.0;
	return x < 0.0 ? 0.5 * (x + 1.0) * (x + 1.0) : 1.0 - 0.5 * (1.0 - x) * (1.0 - x);
}

std::vector<Contribution> makeTriangleFilter(int srcSize, int dstSize)
{
	const double scale = double(srcSize) / dstSize;
	std::vector<Contribution> result(dstSize);
	for (int i = 0; i < dstSize; ++i)
	{
		const double begin = i * scale;
		const double end = begin + scale;
		for (int s = static_cast<int>(std::floor(begin - 1.5)); s <= static_cast<int>(std::ceil(end + 0.5)); ++s)
		{
			const double center = s + 0.5;
			const double weight = (triangleIntegral(end - center) - triangleIntegral(begin - center)) / scale;
			if (weight <= 0.0)
				continue;
			result[i].pixels.push_back(((s % srcSize) + srcSize) % srcSize);
			result[i].weights.push_back(weight);
		}
	}
	return result;
}

void resample(const Image &src, Image &dst)
{
	const std::vector<Contribution> columns = makeTriangleFilter(src.width, dst.width);
	const std::vector<Contribution> rows = makeTriangleFilter(src.height, dst.height);
	for (int y = 0; y < dst.height; ++y)
	{
		for (int x = 0; x < dst.width; ++x)
		{
			double sum[4] = { 0.5, 0.5, 0.5, 0.5 };
			for (size_t j = 0; j < rows[y].weights.size(); ++j)
			{
				const Pixel *row = src.row(rows[y].pixels[j]);
				for (size_t i = 0; i < columns[x].weights.size(); ++i)
				{
					const double weight = rows[y].weights[j] * columns[x].weights[i];
					const Pixel &p = row[columns[x].pixels[i]];
					sum[0] += weight * p.r;
					sum[1] += weight * p.g;
					sum[2] += weight * p.b;
					sum[3] += weight * p.a;
				}
			}
			dst.row(y)[x] = makePixel(static_cast<uint8_t>(sum[0]), static_cast<uint8_t>(sum[1]), static_cast<uint8_t>(sum[2]),
				static_cast<uint8_t>(sum[3]));
		}
	}
}

// The usual mipmap step with exact integer averages.
void halve(const Image &src, Image &dst)
{
	for (int y = 0; y < dst.height; ++y)
	{
		const Pixel *row0 = src.row(std::min(y * 2, src.height - 1));
		const Pixel *row1 = src.row(std::min(y * 2 + 1, src.height - 1));
		Pixel *out = dst.row(y);
		for (int x = 0; x < dst.width; ++x)
		{
			const int x0 = std::min(x * 2, src.width - 1);
			const int x1 = std::min(x * 2 + 1, src.width - 1);
			const Pixel &a = row0[x0], &b = row0[x1], &c = row1[x0], &d = row1[x1];
			out[x] = makePixel(static_cast<uint8_t>((a.r + b.r + c.r + d.r + 2) / 4), static_cast<uint8_t>((a.g + b.g + c.g + d.g + 2) / 4),
				static_cast<uint8_t>((a.b + b.b + c.b + d.b + 2) / 4), static_cast<uint8_t>((a.a + b.a + c.a + d.a + 2) / 4));
		}
	}
}

UINT toPowerOfTwo(UINT size)
{
	UINT result = 1;
	while (result < size)
		result *= 2;
	return result;
}

void fixTextureSize(IDirect3DDevice8 *device, UINT &width, UINT &height, bool cube)
{
	D3DCAPS8 caps;
	if (FAILED(device->GetDeviceCaps(&caps)))
		return;
	if (width == D3DX_DEFAULT)
		width = 256;
	if (height == D3DX_DEFAULT)
		height = 256;
	const DWORD powerOfTwoOnly = cube ? D3DPTEXTURECAPS_CUBEMAP_POW2 : D3DPTEXTURECAPS_POW2;
	if (caps.TextureCaps & powerOfTwoOnly)
	{
		width = toPowerOfTwo(width);
		height = toPowerOfTwo(height);
	}
	if (caps.MaxTextureWidth)
		width = std::min<UINT>(width, caps.MaxTextureWidth);
	if (caps.MaxTextureHeight)
		height = std::min<UINT>(height, caps.MaxTextureHeight);
}

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Textures
// ---------------------------------------------------------------------------------------------------------------------

extern "C" HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE8 device, UINT width, UINT height, UINT mipLevels, DWORD usage,
	D3DFORMAT format, D3DPOOL pool, LPDIRECT3DTEXTURE8 *texture)
{
	if (!device || !texture)
		return D3DERR_INVALIDCALL;
	fixTextureSize(device, width, height, false);
	return device->CreateTexture(width, height, mipLevels == D3DX_DEFAULT ? 0 : mipLevels, usage, format, pool, texture);
}

extern "C" HRESULT WINAPI D3DXCreateCubeTexture(LPDIRECT3DDEVICE8 device, UINT size, UINT mipLevels, DWORD usage, D3DFORMAT format,
	D3DPOOL pool, LPDIRECT3DCUBETEXTURE8 *texture)
{
	if (!device || !texture)
		return D3DERR_INVALIDCALL;
	UINT height = size;
	fixTextureSize(device, size, height, true);
	return device->CreateCubeTexture(size, mipLevels == D3DX_DEFAULT ? 0 : mipLevels, usage, format, pool, texture);
}

extern "C" HRESULT WINAPI D3DXCreateVolumeTexture(LPDIRECT3DDEVICE8 device, UINT width, UINT height, UINT depth, UINT mipLevels,
	DWORD usage, D3DFORMAT format, D3DPOOL pool, LPDIRECT3DVOLUMETEXTURE8 *texture)
{
	if (!device || !texture)
		return D3DERR_INVALIDCALL;
	return device->CreateVolumeTexture(width, height, depth, mipLevels == D3DX_DEFAULT ? 0 : mipLevels, usage, format, pool, texture);
}

// The game reads its textures itself. The caller uses the "missing texture" picture when this fails.
extern "C" HRESULT WINAPI D3DXCreateTextureFromFileExA(LPDIRECT3DDEVICE8, LPCSTR, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, DWORD,
	DWORD, D3DCOLOR, D3DXIMAGE_INFO *, PALETTEENTRY *, LPDIRECT3DTEXTURE8 *texture)
{
	if (texture)
		*texture = nullptr;
	return D3DERR_NOTAVAILABLE;
}

extern "C" HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE8 destSurface, CONST PALETTEENTRY *, CONST RECT *destRect,
	LPDIRECT3DSURFACE8 srcSurface, CONST PALETTEENTRY *, CONST RECT *srcRect, DWORD filter, D3DCOLOR)
{
	if (!destSurface || !srcSurface)
		return D3DERR_INVALIDCALL;

	D3DSURFACE_DESC destDesc, srcDesc;
	HRESULT hr = destSurface->GetDesc(&destDesc);
	if (FAILED(hr) || FAILED(hr = srcSurface->GetDesc(&srcDesc)))
		return hr;

	const RECT destFull = { 0, 0, static_cast<LONG>(destDesc.Width), static_cast<LONG>(destDesc.Height) };
	const RECT srcFull = { 0, 0, static_cast<LONG>(srcDesc.Width), static_cast<LONG>(srcDesc.Height) };
	const RECT dest = destRect ? *destRect : destFull;
	const RECT src = srcRect ? *srcRect : srcFull;
	const LONG destWidth = dest.right - dest.left, destHeight = dest.bottom - dest.top;
	const LONG srcWidth = src.right - src.left, srcHeight = src.bottom - src.top;
	if (destWidth <= 0 || destHeight <= 0 || srcWidth <= 0 || srcHeight <= 0)
		return D3DERR_INVALIDCALL;
	const bool sameSize = (destWidth == srcWidth && destHeight == srcHeight);

	if (sameSize && destDesc.Format == srcDesc.Format)
	{
		// Also the only way for surfaces that cannot be locked, like render targets.
		IDirect3DDevice8 *device = nullptr;
		if (SUCCEEDED(srcSurface->GetDevice(&device)) && device)
		{
			const POINT target = { dest.left, dest.top };
			hr = device->CopyRects(srcSurface, &src, 1, destSurface, &target);
			device->Release();
			if (SUCCEEDED(hr))
				return hr;
		}
	}

	Image from;
	hr = readSurface(srcSurface, src, srcDesc.Format, from);
	if (FAILED(hr))
		return hr;
	if (sameSize)
		return writeSurface(destSurface, dest, destDesc.Format, from);

	Image to;
	to.resize(destWidth, destHeight);
	if ((filter & 0xFFu) == D3DX_FILTER_NONE)
	{
		// No scaling: the part that fits, the rest is transparent black.
		std::fill(to.pixels.begin(), to.pixels.end(), makePixel(0, 0, 0, 0));
		for (int y = 0; y < std::min(to.height, from.height); ++y)
			std::copy_n(from.row(y), std::min(to.width, from.width), to.row(y));
	}
	else
	{
		resample(from, to);
	}
	return writeSurface(destSurface, dest, destDesc.Format, to);
}

// All callers use the box filter on 2D textures.
extern "C" HRESULT WINAPI D3DXFilterTexture(LPDIRECT3DBASETEXTURE8 baseTexture, CONST PALETTEENTRY *, UINT srcLevel, DWORD)
{
	if (!baseTexture || baseTexture->GetType() != D3DRTYPE_TEXTURE)
		return D3DERR_INVALIDCALL;

	IDirect3DTexture8 *texture = static_cast<IDirect3DTexture8 *>(baseTexture);
	if (srcLevel == D3DX_DEFAULT)
		srcLevel = 0;

	Image levels[2];
	int current = 0;
	for (DWORD level = srcLevel; level < texture->GetLevelCount(); ++level)
	{
		D3DSURFACE_DESC desc;
		IDirect3DSurface8 *surface = nullptr;
		HRESULT hr = texture->GetLevelDesc(level, &desc);
		if (FAILED(hr) || FAILED(hr = texture->GetSurfaceLevel(level, &surface)))
			return hr;

		const RECT full = { 0, 0, static_cast<LONG>(desc.Width), static_cast<LONG>(desc.Height) };
		if (level == srcLevel)
		{
			hr = readSurface(surface, full, desc.Format, levels[current]);
		}
		else
		{
			Image &next = levels[current ^ 1];
			next.resize(desc.Width, desc.Height);
			halve(levels[current], next);
			current ^= 1;
			hr = writeSurface(surface, full, desc.Format, next);
		}
		surface->Release();
		if (FAILED(hr))
			return hr;
	}
	return D3D_OK;
}
