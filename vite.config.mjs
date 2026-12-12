import { appendFile, mkdir } from 'node:fs/promises'
import { homedir } from 'node:os'
import { join } from 'node:path'
import { defineConfig } from 'vite'

const directory = join(homedir(), '.local/state/baseline')

export default defineConfig({
  plugins: [
    {
      name: 'local-playtests',
      configureServer(server) {
        server.middlewares.use('/__point', async (req, res) => {
          const local = ['::1', '127.0.0.1', '::ffff:127.0.0.1'].includes(
            req.socket.remoteAddress,
          )
          if (
            !local ||
            req.method !== 'POST' ||
            req.headers.origin !== `http://${req.headers.host}` ||
            req.headers['content-type'] !== 'application/json'
          ) {
            res.writeHead(403).end()
            return
          }
          try {
            let text = ''
            req.setEncoding('utf8')
            for await (const chunk of req) {
              text += chunk
              if (text.length > 131072) return res.writeHead(413).end()
            }
            const point = JSON.parse(text)
            if (!Array.isArray(point?.events) || !Number.isInteger(point.point))
              return res.writeHead(400).end()
            await mkdir(directory, { recursive: true, mode: 0o700 })
            const file =
              req.headers['x-smoke-test'] === '1'
                ? 'smoke.jsonl'
                : 'playtests.jsonl'
            await appendFile(
              join(directory, file),
              JSON.stringify(point) + '\n',
              { mode: 0o600 },
            )
            res.writeHead(204).end()
          } catch (error) {
            server.config.logger.error(String(error))
            res.writeHead(500).end()
          }
        })
      },
    },
  ],
})
