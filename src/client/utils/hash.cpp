#include <std_include.hpp>

#include "hash.hpp"

#include <zlib.h>
#include <utils/string.hpp>

namespace utils::hash
{
	namespace
	{
		const auto crc_length = 8;
		const auto read_buffer_size = 1024 * 1024;

		std::optional<std::uint64_t> get_file_size(const std::string& file)
		{
			std::error_code error{};
			const auto size = std::filesystem::file_size(file, error);
			return error ? std::optional<std::uint64_t>{} : size;
		}
	}

	void file_hash::update(const void* data, const size_t size)
	{
		this->crc_ = crc32(this->crc_, static_cast<const Bytef*>(data), static_cast<uInt>(size));
		this->size_ += size;
	}

	std::string file_hash::get() const
	{
		return utils::string::va("%08lX%llX", this->crc_, this->size_);
	}

	std::string get_file_hash(const std::string& file, const std::function<bool(std::uint64_t, std::uint64_t)>& progress)
	{
		const auto size = get_file_size(file);
		std::ifstream stream(file, std::ios::binary);
		if (!size || !stream.is_open())
		{
			return {};
		}

		file_hash hash{};
		std::string buffer(read_buffer_size, '\0');
		std::uint64_t read_size = 0;

		while (read_size < *size)
		{
			stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
			const auto count = static_cast<size_t>(stream.gcount());
			if (!count)
			{
				return {};
			}

			hash.update(buffer.data(), count);
			read_size += count;

			if (progress && !progress(read_size, *size))
			{
				return {};
			}
		}

		return hash.get();
	}

	bool has_same_size(const std::string& file, const std::string& hash)
	{
		const auto size = get_file_size(file);
		return size && hash.size() > crc_length && hash.substr(crc_length) == utils::string::va("%llX", *size);
	}
}
