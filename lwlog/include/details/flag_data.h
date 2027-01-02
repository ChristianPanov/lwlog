#pragma once

#include "details/pattern/custom_field.h"

namespace lwlog::details::flag
{
	inline constexpr flag_pair level		{ "level",		 'l' };
	inline constexpr flag_pair message		{ "message",	 'v' };

	inline constexpr flag_pair thread_id	{ "thread_id",	 't' };
    inline constexpr flag_pair thread_name	{ "thread_name", 'N' };
	inline constexpr flag_pair process_id	{ "process",	 'p' };

	inline constexpr flag_pair line			{ "line",		 '#' };
	inline constexpr flag_pair path			{ "path",		 '@' };
	inline constexpr flag_pair file			{ "file",		 's' };
	inline constexpr flag_pair function		{ "function",	 '!' };

	inline constexpr flag_pair topic		{ "topic",		 'c' };
	inline constexpr flag_pair full_topic	{ "full_topic",	 'C' };

	inline constexpr flag_pair date				{ "date",				'F' };
	inline constexpr flag_pair date_short		{ "date_short",			'D' };
	inline constexpr flag_pair year				{ "year",				'Y' };
	inline constexpr flag_pair year_short		{ "year_short",			'y' };
	inline constexpr flag_pair month			{ "month",				'm' };
	inline constexpr flag_pair month_name		{ "month_name",			'B' };
	inline constexpr flag_pair month_name_short	{ "month_name_short",	'b' };
	inline constexpr flag_pair day				{ "day",				'd' };
	inline constexpr flag_pair weekday			{ "weekday",			'A' };
	inline constexpr flag_pair weekday_short	{ "weekday_short",		'a' };

	inline constexpr flag_pair time				{ "time",				'T' };
	inline constexpr flag_pair clock_24			{ "clock_24",			'R' };
	inline constexpr flag_pair clock_12			{ "clock_12",			'r' };
	inline constexpr flag_pair ampm				{ "ampm",				'P' };
	inline constexpr flag_pair hour_24			{ "hour_24",			'H' };
	inline constexpr flag_pair hour_12			{ "hour_12",			'I' };
	inline constexpr flag_pair minute			{ "minute",				'M' };
	inline constexpr flag_pair second			{ "second",				'S' };

	inline constexpr flag_pair millisecond		{ "millisecond",		'e' };
	inline constexpr flag_pair microsecond		{ "microsecond",		'f' };
	inline constexpr flag_pair nanosecond		{ "nanosecond",			'E' };
}