<?php
declare(strict_types=1);

header('Content-Type: text/html; charset=UTF-8');
header("Content-Security-Policy: default-src 'none'; img-src 'self'; style-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'");
header('X-Content-Type-Options: nosniff');

if (!in_array($_SERVER['REQUEST_METHOD'] ?? 'GET', ['GET', 'HEAD'], true)) {
    header('Allow: GET, HEAD');
    http_response_code(405);
    exit('Posting is currently closed.');
}

$path = parse_url($_SERVER['REQUEST_URI'] ?? '/', PHP_URL_PATH);
if (!in_array($path, ['/', '/po', '/po/', '/index.php'], true)) {
    http_response_code(404);
    exit('Board not found.');
}

function escape(string $value): string
{
    return htmlspecialchars($value, ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8');
}

/** Escape stored text before adding the board's limited quote formatting. */
function formatBody(string $body, array $knownPosts): string
{
    $paragraphs = preg_split('/\R{2,}/u', trim($body)) ?: [];
    $output = [];
    foreach ($paragraphs as $paragraph) {
        $lines = [];
        foreach (preg_split('/\R/u', $paragraph) ?: [] as $line) {
            $safe = escape($line);
            $safe = preg_replace_callback('/&gt;&gt;([0-9]+)/', static function (array $match) use ($knownPosts): string {
                $id = (int) $match[1];
                return isset($knownPosts[$id])
                    ? '<a href="/po/#post' . $id . '">' . $match[0] . '</a>'
                    : $match[0];
            }, $safe) ?? $safe;
            $lines[] = str_starts_with($line, '>') && !str_starts_with($line, '>>')
                ? '<span class="greentext">' . $safe . '</span>'
                : $safe;
        }
        $output[] = '<p>' . implode('<br>', $lines) . '</p>';
    }
    return implode('', $output);
}

// Optional local override; the appliance uses the default path.
$databasePath = getenv('SUNCHAN_DB') ?: '/var/lib/sunchan/board.sqlite';
try {
    if (!is_file($databasePath)) {
        throw new RuntimeException('Board database missing');
    }
    $database = new PDO('sqlite:' . $databasePath, null, null, [
        PDO::ATTR_ERRMODE => PDO::ERRMODE_EXCEPTION,
        PDO::ATTR_DEFAULT_FETCH_MODE => PDO::FETCH_ASSOC,
        PDO::SQLITE_ATTR_OPEN_FLAGS => PDO::SQLITE_OPEN_READONLY,
    ]);
    $posts = $database->query("SELECT id, thread_id, created_utc, author, subject, body FROM posts WHERE board = 'po' ORDER BY created_utc, id")->fetchAll();
    $uploads = [];
    foreach ($database->query('SELECT post_id, original_name, stored_path FROM uploads') as $upload) {
        $uploads[(int) $upload['post_id']] = $upload;
    }
} catch (Throwable $error) {
    error_log('SunChan: ' . $error->getMessage());
    http_response_code(503);
    exit('SunChan is temporarily unavailable. Please try again later.');
}

$knownPosts = [];
$threads = [];
foreach ($posts as $post) {
    $knownPosts[(int) $post['id']] = true;
    $threadId = (int) $post['thread_id'];
    $threads[$threadId][] = $post;
}
uasort($threads, static function (array $left, array $right): int {
    $lastLeft = $left[count($left) - 1];
    $lastRight = $right[count($right) - 1];
    return strcmp($lastRight['created_utc'], $lastLeft['created_utc'])
        ?: ((int) $lastRight['id'] <=> (int) $lastLeft['id']);
});

$artwork = [
    184760 => ['box-template.pdf', '/assets/box-template.pdf', '/assets/box-template.svg', 'PDF attachment'],
    184610 => ['star-jar.svg', '/assets/star-jar.svg', '/assets/star-jar.svg', 'SVG image'],
    184700 => ['crane-attempt-04.svg', '/assets/crane-attempt-04.svg', '/assets/crane-attempt-04.svg', 'SVG image'],
    184650 => ['tiny-house.svg', '/assets/tiny-house.svg', '/assets/tiny-house.svg', 'SVG image'],
    184550 => ['cube-v3.svg', '/assets/cube-v3.svg', '/assets/cube-v3.svg', 'SVG image'],
];
$firstThreadId = array_key_first($threads);
$lastThreadId = array_key_last($threads);

function attachmentFor(int $postId, array $uploads, array $artwork): ?array
{
    if (isset($uploads[$postId])) {
        $upload = $uploads[$postId];
        return [
            $upload['original_name'],
            '/uploads/po/' . rawurlencode(basename($upload['stored_path'])),
            '/assets/document.svg',
            'PDF attachment',
        ];
    }
    return $artwork[$postId] ?? null;
}

function renderAttachment(array $attachment): void
{
    [$name, $url, $thumbnail, $information] = $attachment;
    $alt = $thumbnail === '/assets/document.svg' ? 'Document preview unavailable' : $name . ' preview';
    ?>
    <div class="file-info">File: <a href="<?= escape($url) ?>"><?= escape($name) ?></a> <span>(<?= escape($information) ?>)</span></div>
    <div class="attachment"><a href="<?= escape($url) ?>"><img src="<?= escape($thumbnail) ?>" alt="<?= escape($alt) ?>" width="145" height="116"></a></div>
    <?php
}
?>
<!doctype html>
<html lang="en">
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <link rel="icon" href="/assets/sun.svg" type="image/svg+xml">
    <link rel="stylesheet" href="/style.css">
    <title>SunChan — /po/ — Papercraft &amp; Origami</title>
</head>
<body>
<main>
    <div class="board-links">
        <span>[ diy / g / <a href="/po/"><b>po</b></a> / sci / trv ] &nbsp; [ art / cook / lit / mu / out / polaroid ]</span>
        <span class="right-links">[ <a href="/">SunChan</a> ]</span>
    </div>
    <header class="masthead">
        <div class="wordmark"><img src="/assets/sun.svg" alt="" width="37" height="37">SunChan</div>
        <h1>/po/ - Papercraft &amp; Origami</h1>
        <p class="tagline">Measure twice. Fold once. Then realize it was the wrong corner.</p>
    </header>
    <hr class="rule">
    <p class="new-thread">[ Posting is currently closed ]</p>
    <div class="board-notice">Welcome to /po/. Share patterns, finished models, and folding tips. Keep it friendly. &nbsp; • &nbsp; All timestamps UTC.</div>
    <nav class="page-options" aria-label="Page navigation">
        <?php if ($firstThreadId !== null): ?>
        [<a href="#post<?= $firstThreadId ?>">Top</a>] &nbsp; [<a href="#post<?= $lastThreadId ?>">Bottom</a>] &nbsp;
        <?php endif; ?>
        <?= count($threads) ?> threads · <?= count($posts) ?> posts
    </nav>

    <?php foreach ($threads as $threadId => $threadPosts): ?>
    <section class="thread" aria-label="<?= escape($threadPosts[0]['subject'] ?: 'Thread ' . $threadId) ?>">
        <?php foreach ($threadPosts as $post):
            $id = (int) $post['id'];
            $isOpeningPost = $id === $threadId;
            $attachment = attachmentFor($id, $uploads, $artwork);
            $timestamp = new DateTimeImmutable($post['created_utc'], new DateTimeZone('UTC'));
            $classes = $isOpeningPost ? 'post op clearfix' : 'post reply' . ($attachment ? ' file-reply clearfix' : '');
        ?>
        <?php if (!$isOpeningPost): ?><div class="reply-row"><span class="reply-arrow" aria-hidden="true">&gt;&gt;</span><?php endif; ?>
        <article class="<?= $classes ?>" id="post<?= $id ?>">
            <?php if ($isOpeningPost && $attachment) { renderAttachment($attachment); } ?>
            <div class="post-header">
                <?php if ($post['subject'] !== ''): ?><span class="subject"><?= escape($post['subject']) ?></span><?php endif; ?>
                <span class="name"><?= escape($post['author']) ?></span>
                <time class="post-time" datetime="<?= escape($post['created_utc']) ?>"><?= escape($timestamp->setTimezone(new DateTimeZone('UTC'))->format('m/d/y(D)H:i:s')) ?></time>
                <a class="post-number" href="/po/#post<?= $id ?>">No.<?= $id ?></a>
            </div>
            <?php if (!$isOpeningPost && $attachment) { renderAttachment($attachment); } ?>
            <div class="post-body"><?= formatBody($post['body'], $knownPosts) ?></div>
        </article>
        <?php if (!$isOpeningPost): ?></div><?php endif; ?>
        <?php endforeach; ?>
        <hr class="thread-separator">
    </section>
    <?php endforeach; ?>

    <footer class="footer">
        <div class="pagination">[<b>0</b>] &nbsp; <?= count($threads) ?> threads · <?= count($posts) ?> posts
            <?php if ($firstThreadId !== null): ?>&nbsp; [<a href="#post<?= $firstThreadId ?>">Return to top</a>]<?php endif; ?>
        </div>
        <p>SunChan · Papercraft &amp; Origami</p>
    </footer>
</main>
</body>
</html>
