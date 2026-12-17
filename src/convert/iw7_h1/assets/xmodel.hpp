#pragma once

namespace zonetool::iw7::converter::h1::xmodel
{
	void dump(XModel* asset);
	void dump_used(const std::string& name);
	bool is_dumped(const std::string& name);
}
