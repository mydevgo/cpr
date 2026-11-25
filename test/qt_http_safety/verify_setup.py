"""回环计数服务：逐进程核对失败无请求，成功保留头和 multipart 字节。"""
import argparse
import hashlib
import http.server
import json
import pathlib
import subprocess
import tempfile
import threading


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', required=True)
    parser.add_argument('--output', required=True)
    parser.add_argument('--suite', choices=['setup', 'callback'], default='setup')
    args = parser.parse_args()
    records = []
    lock = threading.Lock()

    class Handler(http.server.BaseHTTPRequestHandler):
        def handle_request(self):
            data = self.rfile.read(int(self.headers.get('Content-Length', '0')))
            with lock:
                records.append({'method': self.command, 'headers': dict(self.headers),
                                'body': data.decode('latin1')})
            if self.path == '/redirect307':
                self.send_response(307)
                self.send_header('Location', '/echo')
                self.send_header('Content-Length', '0')
                self.end_headers()
                return
            self.send_response(200)
            self.send_header('Content-Length', '2')
            self.end_headers()
            if self.command != 'HEAD':
                self.wfile.write(b'OK')

        do_GET = do_HEAD = do_POST = do_PUT = do_PATCH = do_DELETE = do_OPTIONS = handle_request

        def log_message(self, *_):
            pass

    server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    worker = threading.Thread(target=server.serve_forever, daemon=True)
    worker.start()
    methods = ['GET', 'HEAD', 'POST', 'PUT', 'PATCH', 'DELETE', 'OPTIONS']
    cases = [('easy', 'GET'), ('timeout', 'GET'), ('header-option', 'GET'),
             ('constructor-option', 'GET'), ('resolve', 'GET')]
    cases += [('prepare', method) for method in methods]
    cases += [(f'header-{i}', 'GET') for i in range(1, 4)]
    cases += [('mime-init', 'POST'), ('mime-option', 'POST')]
    cases += [(f'mime-part-{i}', 'POST') for i in range(1, 5)]
    cases += [(f'mime-field-{i}', 'POST') for i in range(1, 16)]
    cases += [('success', method) for method in methods] + [('success-multipart', 'POST')]
    cases += [(scenario, 'GET') for scenario in ['success-tls-default', 'tls-status', 'tls-peer', 'tls-host', 'tls-option']]
    if args.suite == 'callback':
        cases = [(scenario, 'POST' if 'read' in scenario or 'multipart' in scenario else 'GET')
                 for scenario in ['write', 'header', 'progress', 'read', 'oversize-read',
                                  'multipart-read', 'multipart-oversize', 'multipart-seek',
                                  'allocation', 'allocation-body', 'file', 'file-exception', 'debug',
                                  'cancellation-progress', 'legacy',
                                  'overflow-read', 'overflow-header', 'overflow-write',
                                  'overflow-string', 'overflow-file']]
    results = []
    try:
        with tempfile.TemporaryDirectory() as directory:
            source = pathlib.Path(directory) / 'source.bin'
            source.write_bytes(b'FILE\x00CONTENT')
            for scenario, method in cases:
                with lock:
                    before = len(records)
                try:
                    run = subprocess.run([args.exe, scenario,
                                          f'http://127.0.0.1:{server.server_port}/' + ('redirect307' if scenario == 'multipart-seek' else 'echo'),
                                          method, str(source)], capture_output=True, text=True,
                                         encoding='utf-8', errors='replace', timeout=10)
                except subprocess.TimeoutExpired as error:
                    run = subprocess.CompletedProcess(error.cmd, 124,
                                                      (error.stdout or b'').decode(errors='replace'),
                                                      '子进程超时；进程已终止')
                with lock:
                    received = records[before:]
                expected = int(scenario.startswith('success'))
                passed = run.returncode == 0 and (args.suite == 'callback' or len(received) == expected)
                if received and expected:
                    request = received[0]
                    passed &= request['method'] == method
                    passed &= request['headers'].get('X-Safety-A') == 'ALPHA'
                    passed &= request['headers'].get('X-Safety-B') == 'BETA'
                    if scenario == 'success-multipart':
                        passed &= all(marker in request['body'] for marker in
                                      ['FILE\x00CONTENT', 'TEXT', 'STREAM', 'name="buffer"', 'name="file"'])
                results.append({'scenario': scenario, 'method': method, 'exit_code': run.returncode,
                                'received': received, 'stdout': run.stdout, 'stderr': run.stderr,
                                'passed': bool(passed)})
                print(f'{scenario}/{method}: {"PASS" if passed else "FAIL"} exit={run.returncode} requests={len(received)}')
    finally:
        server.shutdown()
        server.server_close()
        worker.join()
    output = pathlib.Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    passed = sum(case['passed'] for case in results)
    output.write_text(json.dumps({'exe': str(pathlib.Path(args.exe).resolve()),
                                 'sha256': hashlib.sha256(pathlib.Path(args.exe).read_bytes()).hexdigest(),
                                 'dll_sha256': hashlib.sha256((pathlib.Path(args.exe).parent / 'cpr.dll').read_bytes()).hexdigest(),
                                 'passed': passed, 'failed': len(results) - passed, 'skipped': 0, 'cases': results}, indent=2), encoding='utf-8')
    return int(passed != len(results))


if __name__ == '__main__':
    raise SystemExit(main())
