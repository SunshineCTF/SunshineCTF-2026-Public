#!/bin/sh

set -e

git init -q
git config user.email "mike@vecnet.io"
git config user.name  "Mike"

# allow browsing the .git directory (CTF challenge behavior)
cat > .git/.htaccess << 'EOF'
Options +Indexes
EOF

# Commit 1 — initial deploy
git add .gitignore
git add index.html
git commit -q -m "initial site deploy"

# Commit 2 — add fetch utility
git add fetch.php
git commit -q -m "add embed preview endpoint"

# Commit 3 — oops, commit secrets
cat > config.php << 'EOF'
<?php
define('MAIL_ADMIN_URL',  'http://127.0.0.1:8025');
define('MAIL_ADMIN_USER', 'vecadmin');
define('MAIL_ADMIN_PASS', 'Emb3dPass2026!');
define('INTERNAL_API_KEY', 'vsk_live_aX92kLmNpQrStUvWxYz');
EOF
git add config.php
git commit -q -m "add internal service config"

# Commit 4 — panic remove it
git rm -q config.php
echo "config.php" >> .gitignore
git add .gitignore
git commit -q -m "REVERT: do not commit secrets"

# Commit 5 — docs and htaccess
git add .htaccess
git commit -q -m "add htaccess"