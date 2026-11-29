#include "Slate.hpp"

#include <SDL3/SDL.h>

namespace Slate
{
	std::unique_ptr<Context> CreateContext(SDL_Window* window)
	{
		if (!window)
			return nullptr;

		return nullptr;
	}
}