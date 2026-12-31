# Historical Basis

4chan's [Still standing](https://blog.4chan.org/post/781845918774394880/still-standing) statement was published on April 26, 2025 UTC. It says:

- The compromise began on April 14 through a bogus PDF upload and outdated software.
- The attacker gained server, database, and administrative-dashboard access, then copied database tables and source code.
- Vandalism alerted moderators, who halted the servers.
- The affected server was replaced and updated; PDF uploads were temporarily disabled.

The statement does **not** identify Ghostscript, its version, a CVE, disguised PostScript, SUID escalation, or the exact post and uploaded file. These details are not established by the primary sources reviewed.

The [Ghostscript FAQ](https://ghostscript.com/faq/) confirms that Ghostscript interprets and renders PDF and PostScript. This supports the challenge's technical premise; it does not establish Ghostscript's involvement in the real incident.

The [4chan FAQ](https://4chan.org/faq) describes proprietary Yotsuba software and multiple servers with a CDN. This VM represents one fictional affected application server.

Suggested disclosure: Inspired by 4chan's April 2025 compromise. The Ghostscript trail, imageboard, posts, files, accounts, timestamps, and forensic evidence in this challenge are fictional.
