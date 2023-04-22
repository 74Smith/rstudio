from unittest.mock import MagicMock
import os

from release_common import (
    OutputWriter,
)


def mock_output_writer():
    output_writer = OutputWriter()
    output_writer.begin = MagicMock()
    output_writer.success = MagicMock()
    output_writer.failure = MagicMock()

    return output_writer


def read_testdata_file(file_path):

    with open(os.path.join("test-data", file_path), "r") as f:
        return f.read()
