#pragma once

#include "script_source.hpp"

namespace zonetool::t7::converter::h1::scripts::translate
{
	struct assets // H1 names, empty when BO3 has no such asset
	{
		std::function<std::string(const std::string&)> model;
		std::function<std::string(const std::string&)> effect;
		std::function<std::string(const std::string&)> sound;
	};

	class translator // of BO3 server functions into H1 script
	{
	public:
		translator(const script_source::library& library, std::set<const script_source::function*> functions, assets assets, std::string map_script);

		bool contains(const script_source::function* function) const;
		void start(const script_source::function& caller, const script_source::call& call); // in the order of BO3
		bool starts(const std::string& scene) const; // by its bundle or its targetname
		bool plays_scenes() const;
		std::string make_start() const;
		std::string make_functions() const;
		const std::set<std::string>& models() const;
		const std::set<std::string>& effects() const;

	private:
		struct code
		{
			std::string text;
			std::set<std::string> helpers;
			std::set<std::string> texts;
			std::set<std::string> models;
			std::set<std::string> effects;
			bool plays_sounds;
			bool plays_scenes;
		};

		const script_source::library& library_;
		assets assets_;
		std::string map_script_;
		std::map<const script_source::function*, code> functions_;
		std::string calls_;
		std::set<std::string> texts_;
		std::set<std::string> helpers_;
		std::set<std::string> models_;
		std::set<std::string> effects_;
		std::map<std::string, std::string> sounds_;
		bool plays_scenes_{};

		friend class writer;
	};
}
