/*
 * TutorialApi.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
 */

#ifndef SESSION_TUTORIAL_API
#define SESSION_TUTORIAL_API

namespace rstudio {
namespace core {
   class Error;
}
}
 
namespace rstudio {
namespace session {
namespace modules { 
namespace tutorial_api {

core::Error initialize();

} // namespace tutorial_api
} // namespace modules
} // namespace session
} // namespace rstudio

#endif // SESSION_TUTORIAL_API

