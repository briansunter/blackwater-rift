import { defineConfig } from "vite";

const repository = process.env.GITHUB_REPOSITORY?.split("/")[1];
const base = process.env.GITHUB_ACTIONS === "true" && repository ? `/${repository}/` : "/";

export default defineConfig({
  base,
  define: {
    /* Build stamp for the ROM URL so a fresh deploy is fetched once and
     * cached afterwards instead of re-downloading on every page load. */
    __ROM_VERSION__: JSON.stringify(Date.now().toString(36))
  },
  build: {
    outDir: "site-dist"
  },
  server: {
    allowedHosts: [".ts.net"],
    headers: {
      "Cross-Origin-Opener-Policy": "same-origin",
      "Cross-Origin-Embedder-Policy": "require-corp"
    }
  }
});
