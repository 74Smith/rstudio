
SESSION_USER1=jeff
SESSION_USER2=at
if [ -f "test-tokens-local.sh" ] ; then
  source test-tokens-local.sh
fi

SERVER_URL="http://localhost:8787"

USER_TOKEN=usersTokenThatIsExactly32Letters
ADMIN_TOKEN=adminTokenThatIsExactly32Letters
ADMIN_READ_ONLY_TOKEN=rd-adminOnlyTokenThatIs32Letters
SUPER_ADMIN_TOKEN=sadminTokenThatHasExactly32Chars

# anything but a valid token
BAD_TOKEN=anythingWeWantInExactly32Letters
