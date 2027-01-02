#pragma once

namespace command
{
	class params
	{
	public:
		params();

		int size() const;
		const char* get(int index) const;
		std::string join(int index) const;
		std::vector<std::string> get_all() const;

		const char* operator[](const int index) const
		{
			return this->get(index);
		}

	private:
		int nesting_;
	};

	class params_sv
	{
	public:
		params_sv();

		int size() const;
		const char* get(int index) const;
		std::string join(int index) const;
		std::vector<std::string> get_all() const;

		const char* operator[](const int index) const
		{
			return this->get(index);
		}

	private:
		int nesting_;
	};

	// Low-level command addition (internal)
	void add_raw(const char* name, void (*callback)());

	// Client commands
	void add(const char* name, const std::function<void(const params&)>& callback, const char* description);
	void add(const char* name, const std::function<void(const params&)>& callback);
	void add(const char* name, const std::function<void()>& callback, const char* description);
	void add(const char* name, const std::function<void()>& callback);

	// Server commands
	void add_sv(const char* name, std::function<void(int, const params_sv&)> callback, const char* description);
	void add_sv(const char* name, std::function<void(int, const params_sv&)> callback);

	// Execute a command
	void execute(std::string command, bool sync = false);

	void set_startup_variable(const std::string& name);

	// Retrieve the description of a command, returns "" if none exists
	std::string get_description(const std::string& name);
}