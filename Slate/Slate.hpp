#pragma once

#include <memory>

struct SDL_Window;

namespace Slate
{
	class Context
	{
	public:
		virtual ~Context() = default;
	};

	std::unique_ptr<Context> CreateContext(SDL_Window* window);
}