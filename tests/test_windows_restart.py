"""Exercise the Windows restart path without requiring a Windows host."""
import importlib.util
import unittest
from unittest.mock import patch

from paths import ROOT

spec = importlib.util.spec_from_file_location('windows_runner', ROOT / 'run.py')
runner = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)


class WindowsRestartTests(unittest.TestCase):
    def setUp(self):
        dll = patch.object(runner.ctypes, 'WinDLL', create=True)
        error = patch.object(runner.ctypes, 'get_last_error', create=True)
        self.kernel = dll.start().return_value
        self.error = error.start()
        self.addCleanup(dll.stop)
        self.addCleanup(error.stop)

    def test_wait_closes_handle_on_success_timeout_and_failure(self):
        handle = 0x100000001
        self.kernel.OpenProcess.return_value = handle
        for status in (0, 258, 0xffffffff):
            with self.subTest(status=status):
                self.kernel.reset_mock()
                self.kernel.WaitForSingleObject.return_value = status
                if status:
                    with self.assertRaises(SystemExit), patch('sys.stderr'):
                        runner.wait_for(123)
                else:
                    runner.wait_for(123)
                self.kernel.WaitForSingleObject.assert_called_once_with(handle, 30000)
                self.kernel.CloseHandle.assert_called_once_with(handle)

    def test_missing_process_is_safe_but_access_denied_stops_restart(self):
        self.kernel.OpenProcess.return_value = None
        self.error.return_value = 87
        runner.wait_for(123)
        self.error.return_value = 5
        with self.assertRaises(SystemExit), patch('sys.stderr'):
            runner.wait_for(123)
        self.kernel.WaitForSingleObject.assert_not_called()

    def test_invalid_pid_stops_before_launch(self):
        for args in ([], ['bad'], ['0'], ['-1'], ['4294967296']):
            with patch('sys.argv', ['run.py', '--after', *args]), patch('sys.stderr'):
                with self.assertRaises(SystemExit):
                    runner.main()
        self.kernel.OpenProcess.assert_not_called()
