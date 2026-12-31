-- Application login role for the Planetary Probe web app.
--
-- This is the role the Flask app authenticates as (and therefore the role that
-- an injected query runs under). It can still reach the intended RCE primitive
-- (COPY ... TO PROGRAM) via the built-in pg_execute_server_program role, but it
-- is NOT a superuser and does not own any objects, so ordinary SQL cannot alter
-- the schema or the seed data.

CREATE ROLE probe WITH LOGIN PASSWORD 'probe_ro_pw';

-- Intended RCE: allow COPY ... TO PROGRAM without granting superuser.
GRANT pg_execute_server_program TO probe;

-- Read-only access to the oracle table (probe is not the owner, and has no
-- INSERT/UPDATE/DELETE/TRUNCATE, so those fail with "permission denied").
GRANT SELECT ON planets TO probe;

-- Make every transaction in this database read-only by default.
ALTER DATABASE spacedb SET default_transaction_read_only = true;
