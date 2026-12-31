# Playwright's official image ships Node + Chromium + all OS deps, version-matched
# to the playwright npm package pinned in package.json.
FROM mcr.microsoft.com/playwright:v1.48.0-jammy

ENV NODE_ENV=production
WORKDIR /app

COPY package.json ./
RUN npm install --omit=dev

COPY . .

# Screenshots are generated at runtime; keep the dir present but empty.
RUN mkdir -p screenshots && rm -f screenshots/*.png || true

EXPOSE 3000
CMD ["node", "server.js"]
