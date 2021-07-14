/*
* Constants.hpp
*
* Copyright (C) 2021 by RStudio, PBC
*
* Unless you have received this program directly from RStudio pursuant
* to the terms of a commercial license agreement with RStudio, then
* this program is licensed to you under the terms of version 3 of the
* GNU Affero General Public License. This program is distributed WITHOUT
* ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
* MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
* AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
*
*/

#ifndef LAUNCHER_IMPLS_SLURM_CONSTANTS_HPP
#define LAUNCHER_IMPLS_SLURM_CONSTANTS_HPP

// Default values
#define kConfDefaultFile "launcher.slurm.conf"
#define kProfilesDefaultFile "launcher.slurm.profiles.conf"
#define kDefaultStoragePath "~/slurm-data"
#define kNoDefault ""

// This is the md5 sum of the string _RSTUDIO_LAUNCHER_SLURM_JOB_END_07a72c6f-f164-4a57-a88e-6915815052ff
#define kStreamEndMagic "a517ba9a76e048d9907316b37bad4c1a"

// These are placement constraint names
#define kGresConstraint "GRES"

#endif
