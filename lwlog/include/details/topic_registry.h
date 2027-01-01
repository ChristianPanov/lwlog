#pragma once

#include <cstdint>
#include <stack>
#include <string>
#include <vector>

namespace lwlog::details
{
	class topic_registry
	{
		struct topic_entry
		{
			std::string full_name;
			std::uint32_t name_offset;
			std::uint8_t parent;
		};

	public:
		void set_separator(std::string_view separator);
		void start_topic(std::string_view topic);
		void end_topic();

		std::uint8_t topic_index() const;
		std::string_view topic(std::uint8_t index) const;
		std::string_view full_topic(std::uint8_t topic_index) const;

	private:
		std::vector<topic_entry> m_topics{ topic_entry{} };
		std::string_view m_separator;
		std::uint8_t m_topic_index{ 0 };
	};
}