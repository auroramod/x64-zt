#pragma once

namespace zonetool::t7
{
	namespace converter::iw7::probe_lighting
	{
		void cube_face(const float d[3], std::uint32_t& face, float& s, float& t);
		void face_direction(std::uint32_t face, float s, float t, float d[3]);

		std::vector<std::uint8_t> read_stream_buffer(const StreamWrappedBuffer* buffer, const char* what);

		struct probe_cube
		{
			std::uint32_t size = 0;
			std::vector<std::vector<float>> levels;

			void sample(float lod, const float dir[3], float out[3]) const;
		};

		probe_cube decode_probe_cube(const GfxImage* image, const std::uint8_t* data, std::size_t size, std::uint32_t slice);

		class evaluator
		{
		public:
			evaluator(const GfxWorld* world, unsigned int state);
			~evaluator();

			evaluator(const evaluator&) = delete;
			evaluator& operator=(const evaluator&) = delete;

			unsigned int volume_count() const;

			unsigned int volume_at(const float p[3]) const;

			void load(unsigned int volume);
			void unload(unsigned int volume);

			void diffuse(unsigned int volume, const float p[3], const float (*normals)[3], std::size_t count, float (*out)[3]) const;

			float texel_size(unsigned int volume, const float p[3]) const;

			std::vector<std::array<float, 7>> local_boxes() const;

		private:
			struct impl;
			std::unique_ptr<impl> impl_;
		};
	}
}
