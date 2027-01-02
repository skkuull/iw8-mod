#pragma once

namespace demonware::protobuf
{
	struct field
	{
		uint32_t tag{};
		uint8_t wire{};
		uint64_t number{};
		std::string bytes;
	};

	inline uint64_t read_varint(const std::string_view data, size_t& offset)
	{
		uint64_t result{};
		for (unsigned shift = 0; shift < 70; shift += 7)
		{
			if (offset >= data.size())
			{
				throw std::runtime_error("Truncated protobuf integer");
			}

			const auto value = static_cast<uint8_t>(data[offset++]);
			if (shift == 63 && value > 1)
			{
				throw std::runtime_error("Overflowing protobuf integer");
			}

			result |= uint64_t(value & 127) << shift;
			if (!(value & 128))
			{
				return result;
			}
		}

		throw std::runtime_error("Invalid protobuf integer");
	}

	inline void write_varint(std::string& data, uint64_t value)
	{
		while (value >= 128)
		{
			data.push_back(static_cast<char>((value & 127) | 128));
			value >>= 7;
		}
		data.push_back(static_cast<char>(value));
	}

	inline void number(std::string& data, const uint32_t tag, const uint64_t value)
	{
		write_varint(data, uint64_t(tag) << 3);
		write_varint(data, value);
	}

	inline void bytes(std::string& data, const uint32_t tag, const std::string_view value)
	{
		write_varint(data, (uint64_t(tag) << 3) | 2);
		write_varint(data, value.size());
		data.append(value);
	}

	class message
	{
	public:
		explicit message(const std::string_view data)
		{
			if (data.size() > 8 * 1024 * 1024)
			{
				throw std::runtime_error("Protobuf message too large");
			}

			size_t offset{};
			while (offset < data.size())
			{
				if (fields_.size() >= 4096)
				{
					throw std::runtime_error("Too many protobuf fields");
				}

				// each field starts with (tag << 3) | wire type
				const auto key = read_varint(data, offset);
				if ((key >> 3) == 0 || (key >> 3) > 0x1FFFFFFF)
				{
					throw std::runtime_error("Invalid protobuf tag");
				}

				field value{static_cast<uint32_t>(key >> 3), static_cast<uint8_t>(key & 7)};
				if (value.wire == 0) // varint
				{
					value.number = read_varint(data, offset);
				}
				else if (value.wire == 1 || value.wire == 2 || value.wire == 5) // 64 bit, length prefixed, 32 bit
				{
					const auto size = value.wire == 2 ? read_varint(data, offset) : uint64_t(value.wire == 1 ? 8 : 4);
					if (size > data.size() - offset)
					{
						throw std::runtime_error("Truncated protobuf field");
					}

					if (value.wire == 2)
					{
						value.bytes.assign(data.substr(offset, static_cast<size_t>(size)));
					}
					else
					{
						std::memcpy(&value.number, data.data() + offset, static_cast<size_t>(size));
					}

					offset += static_cast<size_t>(size);
				}
				else
				{
					throw std::runtime_error("Unsupported protobuf wire type");
				}

				fields_.push_back(std::move(value));
			}
		}

		const std::vector<field>& fields() const
		{
			return fields_;
		}

		// the first length prefixed field with this tag, or empty
		std::string string(const uint32_t tag) const
		{
			for (const auto& value : fields_)
			{
				if (value.tag == tag && value.wire == 2)
				{
					return value.bytes;
				}
			}

			return {};
		}

	private:
		std::vector<field> fields_;
	};
}
