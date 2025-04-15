
# All sessions and jobs started on behalf of this user
SESSION_USER1=jeff
# Admin tokens created with this user. They need to be different for the auth tests
SESSION_USER2=at

SERVER_URL="http://localhost:8787"

if [ -f "test-tokens-local.sh" ] ; then
  source test-tokens-local.sh
fi

USER_TOKEN=usersTokenThatIsExactly32Letters
ADMIN_TOKEN=adminTokenThatIsExactly32Letters
ADMIN_READ_ONLY_TOKEN=rd-adminOnlyTokenThatIs32Letters
SUPER_ADMIN_TOKEN=sadminTokenThatHasExactly32Chars

NOUSER_TOKEN=noUserTokenForTestingNoUserAuths

# anything but a valid token
BAD_TOKEN=anythingWeWantInExactly32Letters
