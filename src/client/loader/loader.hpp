#pragma once
#include <utils/nt.hpp>

class loader final
{
public:
	FARPROC load_library(const std::string& filename, uint64_t* base_address) const;

	void set_import_resolver(const std::function<void*(const std::string&, const std::string&)>& resolver);

private:
	std::function<void*(const std::string&, const std::string&)> import_resolver_;

	void load_imports(const utils::nt::library& target) const;
	void load_exception_table(const utils::nt::library& target) const;
	void load_tls(const utils::nt::library& target) const;
};
