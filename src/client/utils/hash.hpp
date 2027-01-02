#pragma once

namespace utils::hash
{
	class file_hash
	{
	public:
		void update(const void* data, size_t size);
		std::string get() const;

	private:
		unsigned long crc_ = 0;
		std::uint64_t size_ = 0;
	};

	std::string get_file_hash(const std::string& file, const std::function<bool(std::uint64_t, std::uint64_t)>& progress = {});
	bool has_same_size(const std::string& file, const std::string& hash);
}
