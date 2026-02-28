import types
import unittest
from unittest.mock import patch

from user_utils import get_username


class GetUsernameTests(unittest.TestCase):
    def test_uses_getlogin_when_available(self):
        with patch("user_utils.os.getlogin", return_value="alice"):
            self.assertEqual(get_username(), "alice")

    def test_falls_back_to_user_env(self):
        with patch("user_utils.os.getlogin", side_effect=OSError), patch.dict(
            "user_utils.os.environ", {"USER": "bob"}, clear=True
        ), patch("user_utils.pwd.getpwuid") as getpwuid:
            self.assertEqual(get_username(), "bob")
            getpwuid.assert_not_called()

    def test_prefers_user_over_logname_env(self):
        with patch("user_utils.os.getlogin", side_effect=OSError), patch.dict(
            "user_utils.os.environ", {"USER": "bob", "LOGNAME": "carol"}, clear=True
        ), patch("user_utils.pwd.getpwuid") as getpwuid:
            self.assertEqual(get_username(), "bob")
            getpwuid.assert_not_called()

    def test_falls_back_to_logname_env(self):
        with patch("user_utils.os.getlogin", side_effect=OSError), patch.dict(
            "user_utils.os.environ", {"LOGNAME": "carol"}, clear=True
        ), patch("user_utils.pwd.getpwuid") as getpwuid:
            self.assertEqual(get_username(), "carol")
            getpwuid.assert_not_called()

    def test_falls_back_to_logname_when_user_empty(self):
        with patch("user_utils.os.getlogin", side_effect=OSError), patch.dict(
            "user_utils.os.environ", {"USER": "", "LOGNAME": "carol"}, clear=True
        ), patch("user_utils.pwd.getpwuid") as getpwuid:
            self.assertEqual(get_username(), "carol")
            getpwuid.assert_not_called()

    def test_falls_back_to_pwd_lookup(self):
        pw_entry = types.SimpleNamespace(pw_name="dave")
        with patch("user_utils.os.getlogin", side_effect=OSError), patch.dict(
            "user_utils.os.environ", {}, clear=True
        ), patch("user_utils.os.getuid", return_value=4242), patch(
            "user_utils.pwd.getpwuid", return_value=pw_entry
        ) as getpwuid:
            self.assertEqual(get_username(), "dave")
            getpwuid.assert_called_once_with(4242)

    def test_exits_when_no_username_sources(self):
        with patch("user_utils.os.getlogin", side_effect=OSError), patch.dict(
            "user_utils.os.environ", {}, clear=True
        ), patch("user_utils.pwd.getpwuid", side_effect=KeyError), patch(
            "user_utils.os.getuid", return_value=1234
        ):
            with self.assertRaises(SystemExit) as ctx:
                get_username()
            self.assertEqual(
                str(ctx.exception), "Error: Cannot determine username for UID 1234"
            )


if __name__ == "__main__":
    unittest.main()
