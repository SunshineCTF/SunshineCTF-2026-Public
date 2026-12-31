# Used Goods of Tommorow

Used Goods of Tommorow is a medium difficulty web challenge that requires players to enumerate and exploit a vulnerable GraphQL API with [introspection](https://graphql.org/learn/introspection/) and [mutations](https://graphql.org/learn/mutations/) with [bad access control](https://owasp.org/www-community/Broken_Access_Control).

## Deployment

```
docker compose build
docker compose up -d
```

The challenge is served on http://localhost:8025

## Changing the Flag

Change the flag in the `flag.txt` file.

## Running solve.py

```
pip install requests
python3 solve.py                      # defaults to http://localhost:8025
python3 solve.py http://target:8025
```
