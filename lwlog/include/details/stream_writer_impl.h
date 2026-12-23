#pragma once

#include "stream_writer.h"

namespace lwlog::details
{
	template<typename FlushPolicy>
	stream_writer<FlushPolicy>::stream_writer(std::FILE* stream)
		: m_stream{ stream }
	{
		std::setvbuf(m_stream, nullptr, _IOFBF, FlushPolicy::buffer_size);
	}

	template<typename FlushPolicy>
	stream_writer<FlushPolicy>::stream_writer(std::string_view path)
		: m_path{ path }
	{
		const auto parent{ m_path.parent_path() };
		if (!parent.empty())
		{
			std::filesystem::create_directory(parent);
		}

		m_stream = std::fopen(m_path.string().data(), "a");

		if (m_stream != nullptr)
		{
			m_file_buffer.reset(new char[FlushPolicy::buffer_size]);
			std::setvbuf(m_stream, m_file_buffer.get(), _IOFBF, FlushPolicy::buffer_size);
		}
	}

	template<typename FlushPolicy>
	stream_writer<FlushPolicy>::~stream_writer()
	{
		if (!m_path.empty() && m_stream != nullptr)
		{
			std::fclose(m_stream);
			m_stream = nullptr;
		}
	}

	template<typename FlushPolicy>
	void stream_writer<FlushPolicy>::write(std::string_view message) const
	{
		if (m_stream != nullptr)
		{
			std::fwrite(message.data(), message.size(), 1, m_stream);
			FlushPolicy::flush(m_stream);
		}
	}

	template<typename FlushPolicy>
	std::FILE* stream_writer<FlushPolicy>::handle() const
	{
		return m_stream;
	}

	template<typename FlushPolicy>
	std::filesystem::path& stream_writer<FlushPolicy>::filesystem_path()
	{
		return m_path;
	}
}