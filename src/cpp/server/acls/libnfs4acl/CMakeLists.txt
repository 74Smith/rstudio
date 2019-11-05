#
# CMakeLists.txt
#
# Copyright (C) 2009-17 by RStudio, Inc.
#
# Unless you have received this program directly from RStudio pursuant
# to the terms of a commercial license agreement with RStudio, then
# this program is licensed to you under the terms of version 3 of the
# GNU Affero General Public License. This program is distributed WITHOUT
# ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
# MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
# AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
#
#

set(LIBNFS4ACL_SOURCE_FILES
	acl_nfs4_copy_acl.c
	acl_nfs4_get_who.c
	acl_nfs4_get_whotype.c
	acl_nfs4_set_who.c
	acl_nfs4_xattr_load.c
	acl_nfs4_xattr_pack.c
	acl_nfs4_xattr_size.c
	nfs4_ace_from_string.c
	nfs4_acl_for_path.c
	nfs4_acl_spec_from_file.c
	nfs4_acl_utils.c
	nfs4_get_ace_access.c
	nfs4_get_ace_flags.c
	nfs4_get_ace_type.c
	nfs4_insert_file_aces.c
	nfs4_insert_string_aces.c
	nfs4_free_acl.c
	nfs4_new_acl.c
	nfs4_new_ace.c
	nfs4_print_acl.c
	nfs4_print_ace.c
	nfs4_print_ace_verbose.c
	nfs4_remove_file_aces.c
	nfs4_remove_string_aces.c
	nfs4_set_acl.c
	strtoul_reals.c
)

set(LIBNFS4ACL_HEADER_FILES
   ../include/libacl_nfs4.h
   ../include/nfs4.h
)

include_directories(
   ../include
)

add_library(nfs4acl ${LIBNFS4ACL_SOURCE_FILES} ${LIBNFS4ACL_HEADER_FILES})
define_source_file_names(nfs4acl)

# set link dependencies
target_link_libraries(nfs4acl 
   attr
   ${SERVER_SYSTEM_LIBRARIES}
)

