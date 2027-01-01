#include "topic_registry.h"

namespace lwlog::details
{
    void topic_registry::set_separator(std::string_view separator)
    {
        m_separator = separator;
    }

    void topic_registry::start_topic(std::string_view topic)
    {
        std::string full_name;
        
        if (m_topic_index != 0)
        {
            const auto& parent{ m_topics[m_topic_index] };

            full_name.reserve(parent.full_name.size() + m_separator.size() + topic.size());

            full_name.append(parent.full_name);
            full_name.append(m_separator);
        }

        const auto name_offset{ static_cast<std::uint32_t>(full_name.size()) };

        full_name.append(topic);

        m_topics.push_back({ std::move(full_name), name_offset, m_topic_index });

        m_topic_index = static_cast<std::uint8_t>(m_topics.size() - 1);
    }

    void topic_registry::end_topic()
    {
        m_topic_index = m_topics[m_topic_index].parent;
    }

    std::uint8_t topic_registry::topic_index() const
    {
        return m_topic_index;
    }

    std::string_view topic_registry::topic(std::uint8_t index) const
    {
        const auto& entry{ m_topics[index] };

        return std::string_view{ entry.full_name }.substr(entry.name_offset);
    }

    std::string_view topic_registry::full_topic(std::uint8_t topic_index) const
    {
        return  m_topics[topic_index].full_name;
    }
}