#pragma once

namespace zonetool::iw8
{
	struct StreamingInfo;
}

namespace zonetool::iw8::converter::backport::common_refs
{
	void note_streaming_info(const StreamingInfo* info);
	void dump_missing(const std::string& zone_name);
}
