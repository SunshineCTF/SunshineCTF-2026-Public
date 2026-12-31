<?php
declare(strict_types=1);

const UPSTREAM = 'http://chromadb:8000';
const MAX_REQUEST_BYTES = 65536;
const MAX_RESPONSE_BYTES = 1048576;

function deny(int $status, string $message): never {
    http_response_code($status);
    header('Content-Type: application/json');
    header('X-Content-Type-Options: nosniff');
    echo json_encode(['error' => $message], JSON_UNESCAPED_SLASHES);
    exit;
}

function allowed_path(string $method, string $path, string $query): bool {
    if ($query !== '' && !preg_match('/^(?:(?:limit|offset)=[0-9]+)(?:&(?:limit|offset)=[0-9]+)?$/D', $query)) {
        return false;
    }

    if ($method === 'GET') {
        $exact = [
            '/api/v2',
            '/api/v2/heartbeat',
            '/api/v2/version',
            '/api/v2/pre-flight-checks',
            '/api/v2/auth/identity',
            '/api/v2/tenants/default_tenant',
            '/api/v2/tenants/default_tenant/databases/default_database',
        ];
        if (in_array($path, $exact, true)) {
            return $query === '';
        }

        $base = '/api/v2/tenants/default_tenant/databases/default_database/collections';
        if ($path === $base) {
            return true;
        }
        $uuid = '[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}';
        if (preg_match('#^' . preg_quote($base, '#') . '/(?:VecNetDB|' . $uuid . ')(?:/count)?$#D', $path)) {
            return $query === '';
        }
        return false;
    }

    return $method === 'POST'
        && $query === ''
        && (bool) preg_match('#^/api/v2/tenants/default_tenant/databases/default_database/collections/[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}/get$#D', $path);
}

$method = $_SERVER['REQUEST_METHOD'] ?? '';
$requestUri = $_SERVER['REQUEST_URI'] ?? '';
if (str_contains($requestUri, '%') || str_contains($requestUri, '//') || isset($_SERVER['HTTP_X_HTTP_METHOD_OVERRIDE'])) {
    deny(403, 'route not allowed');
}

$path = parse_url($requestUri, PHP_URL_PATH);
$query = parse_url($requestUri, PHP_URL_QUERY) ?? '';
if (!is_string($path) || !allowed_path($method, $path, $query)) {
    deny(403, 'route not allowed');
}

$declaredLength = filter_input(INPUT_SERVER, 'CONTENT_LENGTH', FILTER_VALIDATE_INT);
if ($declaredLength !== null && $declaredLength !== false && $declaredLength > MAX_REQUEST_BYTES) {
    deny(413, 'request too large');
}
$body = file_get_contents('php://input', false, null, 0, MAX_REQUEST_BYTES + 1);
if ($body === false || strlen($body) > MAX_REQUEST_BYTES) {
    deny(413, 'request too large');
}
if ($method === 'GET' && $body !== '') {
    deny(400, 'unexpected request body');
}
if ($method === 'POST') {
    json_decode($body, true);
    if ($body === '' || json_last_error() !== JSON_ERROR_NONE) {
        deny(400, 'invalid JSON body');
    }
}

$response = '';
$tooLarge = false;
$ch = curl_init(UPSTREAM . $path . ($query === '' ? '' : '?' . $query));
curl_setopt_array($ch, [
    CURLOPT_CUSTOMREQUEST => $method,
    CURLOPT_CONNECTTIMEOUT => 2,
    CURLOPT_TIMEOUT => 10,
    CURLOPT_FOLLOWLOCATION => false,
    CURLOPT_PROTOCOLS => CURLPROTO_HTTP,
    CURLOPT_HTTPHEADER => ['Accept: application/json', 'Content-Type: application/json'],
    CURLOPT_POSTFIELDS => $method === 'POST' ? $body : null,
    CURLOPT_WRITEFUNCTION => static function ($handle, string $chunk) use (&$response, &$tooLarge): int {
        if (strlen($response) + strlen($chunk) > MAX_RESPONSE_BYTES) {
            $tooLarge = true;
            return 0;
        }
        $response .= $chunk;
        return strlen($chunk);
    },
]);

$ok = curl_exec($ch);
$status = (int) curl_getinfo($ch, CURLINFO_RESPONSE_CODE);
$contentType = (string) curl_getinfo($ch, CURLINFO_CONTENT_TYPE);
curl_close($ch);

if ($tooLarge) {
    deny(502, 'upstream response too large');
}
if ($ok === false || $status < 100) {
    deny(502, 'upstream unavailable');
}

http_response_code($status);
header('Content-Type: ' . ($contentType !== '' ? $contentType : 'application/json'));
header('X-Content-Type-Options: nosniff');
echo $response;
