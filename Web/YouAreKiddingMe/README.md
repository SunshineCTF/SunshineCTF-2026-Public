# You Are Kidding Me

You Are Kidding Me is a medium difficulty web challenge that requires players to forge an admin [JWT](https://jwt.io/introduction) by abusing the [`kid` header](https://datatracker.ietf.org/doc/html/rfc7515#section-4.1.4), which names the on-disk signing key file and is used unsanitised, allowing [path traversal](https://owasp.org/www-community/attacks/Path_Traversal) and [bad access control](https://owasp.org/www-community/Broken_Access_Control).

## Deployment

```
docker compose build
docker compose up -d
```

The challenge is served on http://localhost:8016

## Changing the Flag

Change the flag in the `flag.txt` file.

## Running solve.py

```
python3 solve.py                      # defaults to http://localhost:8016
python3 solve.py http://target:8016
python3 solve.py --route a            # key-signing route only
python3 solve.py --route b            # LFI route only
```
