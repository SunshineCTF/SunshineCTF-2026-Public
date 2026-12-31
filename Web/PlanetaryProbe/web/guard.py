def bool_response(found: bool) -> str:
    # helper: choose template based on a boolean outcome (keeps it "blind")
    return "found.html" if found else "not_found.html"
