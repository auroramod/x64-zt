#pragma once

namespace d3d9_shader
{
	enum class opcode : std::uint16_t
	{
		nop = 0,
		mov = 1,
		add = 2,
		sub = 3,
		mad = 4,
		mul = 5,
		rcp = 6,
		rsq = 7,
		dp3 = 8,
		dp4 = 9,
		min = 10,
		max = 11,
		slt = 12,
		sge = 13,
		exp = 14,
		log = 15,
		lit = 16,
		dst = 17,
		lrp = 18,
		frc = 19,
		m4x4 = 20,
		m4x3 = 21,
		m3x4 = 22,
		m3x3 = 23,
		m3x2 = 24,
		call = 25,
		callnz = 26,
		loop = 27,
		ret = 28,
		endloop = 29,
		label = 30,
		dcl = 31,
		pow = 32,
		crs = 33,
		sgn = 34,
		abs = 35,
		nrm = 36,
		sincos = 37,
		rep = 38,
		endrep = 39,
		if_ = 40,
		ifc = 41,
		else_ = 42,
		endif = 43,
		break_ = 44,
		breakc = 45,
		mova = 46,
		defb = 47,
		defi = 48,
		texkill = 65,
		texld = 66,
		def = 81,
		cmp = 88,
		dp2add = 90,
		dsx = 91,
		dsy = 92,
		texldd = 93,
		setp = 94,
		texldl = 95,
		breakp = 96,
		comment = 0xFFFE,
		end = 0xFFFF,
	};

	enum class register_type : std::uint8_t
	{
		temp = 0,
		input = 1,
		constant = 2,
		address = 3, // texture in a pixel shader
		rasterizer_output = 4,
		attribute_output = 5,
		output = 6,
		constant_int = 7,
		color_output = 8,
		depth_output = 9,
		sampler = 10,
		constant_bool = 14,
		loop = 15,
		misc = 17,
		label = 18,
		predicate = 19,
	};

	enum class usage : std::uint8_t
	{
		position = 0,
		blend_weight = 1,
		blend_indices = 2,
		normal = 3,
		point_size = 4,
		texcoord = 5,
		tangent = 6,
		binormal = 7,
		tess_factor = 8,
		position_transformed = 9,
		color = 10,
		fog = 11,
		depth = 12,
		sample = 13,
	};

	enum class sampler_type : std::uint8_t
	{
		unknown = 0,
		texture_2d = 2,
		texture_cube = 3,
		texture_volume = 4,
	};

	enum class comparison : std::uint8_t
	{
		greater = 1,
		equal = 2,
		greater_equal = 3,
		less = 4,
		not_equal = 5,
		less_equal = 6,
	};

	enum class sample_mode : std::uint8_t
	{
		normal = 0,
		project = 1,
		bias = 2,
	};

	enum class misc_register : std::uint8_t
	{
		position = 0,
		face = 1,
	};

	struct register_id
	{
		register_type type;
		std::uint16_t index;

		auto operator<=>(const register_id&) const = default;
	};

	struct destination
	{
		register_id reg;
		std::uint8_t mask;
		bool saturate;
	};

	struct source
	{
		register_id reg;
		std::array<std::uint8_t, 4> swizzle;
		bool negate;
		bool absolute;
	};

	struct instruction
	{
		opcode op;
		std::uint8_t control;
		std::optional<destination> dest;
		std::vector<source> sources;
	};

	struct declaration
	{
		usage semantic;
		std::uint8_t semantic_index;
		register_id reg;
		std::uint8_t mask;
	};

	struct program
	{
		bool is_pixel;
		std::uint8_t major;
		std::uint8_t minor;
		std::vector<instruction> instructions;
		std::vector<declaration> inputs;
		std::vector<declaration> outputs;
		std::map<std::uint16_t, sampler_type> samplers;
		std::map<std::uint16_t, std::array<float, 4>> constants;
		std::map<std::uint16_t, std::array<std::int32_t, 4>> int_constants;
	};

	program parse(std::span<const std::uint32_t> tokens);
	std::uint32_t temp_count(const program& program);
	std::string dump(const program& program);
}
