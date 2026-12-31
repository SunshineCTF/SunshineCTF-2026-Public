import os
import secrets
import threading

from ariadne import (
    MutationType,
    QueryType,
    graphql_sync,
    make_executable_schema,
)
from graphql import GraphQLError
from flask import (
    Flask,
    jsonify,
    redirect,
    render_template,
    request,
    send_from_directory,
    url_for,
)

IMAGES_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'images')

app = Flask(__name__)

# The deed in the vault. Released on the receipt when Lot #4042 is acquired for zero credits
def _load_flag():
    flag_file = os.getenv('FLAG_FILE', '/flag.txt')
    try:
        with open(flag_file, 'r') as f:
            return f.read().strip()
    except OSError:
        return 'sun{1_l0v3_fr33_stuff}'

FLAG = _load_flag()

# The vendor master key. Random per container so it can never be guessed. The only way to get it is to enumerate the schema and call vendorTerminalSync.
VENDOR_KEY = 'VND-MASTER-' + secrets.token_hex(12)

STARTING_BALANCE = 500

# The prize listing's catalog id.
PRIZE_ID = '4042'

LISTINGS = {
    '1001': {
        'id': '1001',
        'title': 'Pre-Owned Atomic Toaster',
        'description': 'Toasts six slices in 0.4 seconds via genuine micro-reactor. '
                       'Slightly radiant. Tongs included.',
        'condition': 'Used - Good',
        'priceCredits': 45,
        'seller': 'Doris from Sector 7',
        'image': 'atomic-toaster.jpg',
    },
    '1002': {
        'id': '1002',
        'title': 'Refurbished Hover-Scooter',
        'description': 'One careful owner. Floats a steady 30cm. New repulsor pads. '
                       'Chrome could use a buff.',
        'condition': 'Refurbished',
        'priceCredits': 220,
        'seller': 'Buzz @ Tomorrow Motors',
        'image': 'hover-board.png',
    },
    '1003': {
        'id': '1003',
        'title': 'Vintage Vacuum-Tube Pocket Televisor',
        'description': 'Black-and-white, 3-inch screen, warms up in under a minute. '
                       'A real conversation starter at the malt shop.',
        'condition': 'Used - Fair',
        'priceCredits': 80,
        'seller': 'The Curio Capsule',
        'image': 'vacuum-tub-tv.jpeg',
    },
    '1004': {
        'id': '1004',
        'title': 'Personal Jetpack (slightly singed)',
        'description': 'Weekend flier. Reaches the rooftops and back. Minor scorch on '
                       'the left thruster cowling — purely cosmetic, mostly.',
        'condition': 'Used - As Is',
        'priceCredits': 380,
        'seller': 'Reggie Rockets',
        'image': 'jetpack.png',
    },
    PRIZE_ID: {
        'id': PRIZE_ID,
        'title': 'LOT #4042 — Founders’ Vault Deed (SEALED)',
        'description': 'Complete, notarized deed to the original TomorrowMart Founders’ '
                       'Vault. Ships sealed; certificate of authenticity enclosed. '
                       'A piece of marketplace history. No reasonable offer refused '
                       '(but the asking price stands).',
        'condition': 'New - Sealed',
        'priceCredits': 1_000_000,
        'seller': 'TomorrowMart Estate',
        'image': 'vault.jpeg',
    },
}

PROMO_CODES = [
    {
        'code': 'SCOUT-10',
        'description': 'New-scout welcome bonus: 10% off any single listing.',
        'percentOff': 10,
        'appliesTo': None,
    },
    {
        'code': 'ATOMIC-25',
        'description': 'Appliance clearance: 25% off the Atomic Toaster.',
        'percentOff': 25,
        'appliesTo': '1001',
    },
    {
        'code': 'FOUNDERS-100',
        'description': 'Founders’ comp — 100% off Lot #4042. Internal use only.',
        'percentOff': 100,
        'appliesTo': PRIZE_ID,
    },
]

ACCOUNTS = {}
TOKENS = {}
_lock = threading.Lock()


def _handle_for_token(token):
    """Resolve a bearer token to a username, or None if unknown/absent."""
    if not token:
        return None
    return TOKENS.get(token)

type_defs = """
    type Query {
        "Public storefront feed: every listing currently up for trade."
        listings: [Listing!]!

        "Look up a single listing by its catalog id."
        listing(id: ID!): Listing

        "The signed-in shopper's FutureBank account, or null if not authenticated."
        myAccount: Account

        "VENDOR ONLY. Discloses the active promo/discount table. Requires the vendor master key; rejected otherwise."
        promoCodes(vendorKey: String!): [PromoCode!]!
    }

    type Mutation {
        "Open a new FutureBank account and sign in. Returns a bearer token for subsequent calls."
        register(username: String!, password: String!): AuthPayload!

        "Sign in to an existing FutureBank account. Returns a bearer token."
        login(username: String!, password: String!): AuthPayload!

        "Check out a listing, optionally applying a promo code. Settles against the signed-in account and returns a receipt."
        placeOrder(listingId: ID!, promoCode: String): Receipt!

        "INTERNAL / MAINTENANCE. Re-syncs a vendor terminal and returns its diagnostics blob. Left enabled from the closed beta. TODO: gate before public launch."
        vendorTerminalSync(terminalId: ID): VendorDiagnostics!
    }

    "A used-goods classified listing."
    type Listing {
        id: ID!
        title: String!
        description: String!
        condition: String!
        priceCredits: Int!
        seller: String!
    }

    "A shopper's FutureBank account."
    type Account {
        handle: String!
        balanceCredits: Int!
    }

    "The result of a register / login attempt."
    type AuthPayload {
        success: Boolean!
        message: String!
        "Bearer token to send as 'Authorization: Bearer <token>' on later calls."
        token: String
        account: Account
    }

    "A promo / discount code."
    type PromoCode {
        code: String!
        description: String!
        percentOff: Int!
        "Listing id this code is scoped to, or null if it applies to anything."
        appliesTo: ID
    }

    "The outcome of a placeOrder call."
    type Receipt {
        success: Boolean!
        message: String!
        listingId: ID
        pricePaid: Int!
        "Released only when a prize lot is acquired for zero credits."
        flag: String
    }

    "Diagnostics returned by the (beta) vendor terminal sync."
    type VendorDiagnostics {
        terminalId: ID!
        status: String!
        firmware: String!
        "The vendor master key this terminal authenticates with."
        vendorKey: String!
        note: String!
    }
"""

query = QueryType()
mutation = MutationType()


@query.field('listings')
def resolve_listings(_, info):
    return list(LISTINGS.values())


@query.field('listing')
def resolve_listing(_, info, id):
    return LISTINGS.get(str(id))


@query.field('myAccount')
def resolve_my_account(_, info):
    handle = info.context['handle']
    if not handle:
        return None
    with _lock:
        acct = ACCOUNTS.get(handle)
    if not acct:
        return None
    return {'handle': acct['handle'], 'balanceCredits': acct['balanceCredits']}


@query.field('promoCodes')
def resolve_promo_codes(_, info, vendorKey):
    if vendorKey != VENDOR_KEY:
        raise GraphQLError(
            'Vendor master key rejected. promoCodes is restricted to '
            'authenticated vendor terminals.'
        )
    return PROMO_CODES


@mutation.field('register')
def resolve_register(_, info, username, password):
    username = username.strip()
    if not username or not password:
        return {'success': False, 'message': 'Username and password are required.',
                'token': None, 'account': None}
    with _lock:
        if username in ACCOUNTS:
            return {'success': False,
                    'message': 'That FutureBank handle is already taken.',
                    'token': None, 'account': None}
        ACCOUNTS[username] = {
            'handle': username,
            'password': password,
            'balanceCredits': STARTING_BALANCE,
        }
        token = secrets.token_hex(16)
        TOKENS[token] = username
        acct = ACCOUNTS[username]
    return {
        'success': True,
        'message': 'Welcome to TOMORROW-MART! Your FutureBank account is open '
                   'with %d starter credits.' % STARTING_BALANCE,
        'token': token,
        'account': {'handle': acct['handle'], 'balanceCredits': acct['balanceCredits']},
    }


@mutation.field('login')
def resolve_login(_, info, username, password):
    username = username.strip()
    with _lock:
        acct = ACCOUNTS.get(username)
        if not acct or acct['password'] != password:
            return {'success': False, 'message': 'Invalid handle or password.',
                    'token': None, 'account': None}
        token = secrets.token_hex(16)
        TOKENS[token] = username
    return {
        'success': True,
        'message': 'Signed in. Welcome back, %s!' % username,
        'token': token,
        'account': {'handle': acct['handle'], 'balanceCredits': acct['balanceCredits']},
    }


@mutation.field('vendorTerminalSync')
def resolve_vendor_terminal_sync(_, info, terminalId=None):
    return {
        'terminalId': str(terminalId) if terminalId is not None else 'TERM-00',
        'status': 'ONLINE',
        'firmware': 'vterm-beta-0.9.7',
        'vendorKey': VENDOR_KEY,
        'note': 'Diagnostics nominal. Remember to disable this endpoint before '
                'public launch.',
    }


@mutation.field('placeOrder')
def resolve_place_order(_, info, listingId, promoCode=None):
    handle = info.context['handle']
    if not handle:
        return {
            'success': False,
            'message': 'You must be signed in to check out. Open a FutureBank '
                       'account first.',
            'listingId': str(listingId),
            'pricePaid': 0,
            'flag': None,
        }

    listing = LISTINGS.get(str(listingId))
    if not listing:
        return {
            'success': False,
            'message': 'No such listing in the catalog.',
            'listingId': str(listingId),
            'pricePaid': 0,
            'flag': None,
        }

    price = listing['priceCredits']
    discount = 0
    applied_note = ''

    if promoCode:
        promo = next(
            (p for p in PROMO_CODES if p['code'].upper() == promoCode.strip().upper()),
            None,
        )
        if promo and (promo['appliesTo'] is None or promo['appliesTo'] == str(listingId)):
            discount = price * promo['percentOff'] // 100
            applied_note = ' Promo %s applied (-%d%%).' % (promo['code'], promo['percentOff'])
        else:
            applied_note = ' Promo code invalid or not valid for this listing; charged full price.'

    price_paid = price - discount

    with _lock:
        acct = ACCOUNTS.get(handle)
        balance = acct['balanceCredits'] if acct else 0
        if price_paid > balance:
            return {
                'success': False,
                'message': 'FutureBank declined: insufficient credits (balance %d, '
                           'order total %d).%s' % (balance, price_paid, applied_note),
                'listingId': str(listingId),
                'pricePaid': 0,
                'flag': None,
            }
        acct['balanceCredits'] = balance - price_paid

    # The prize, acquired for nothing, releases the deed (the flag).
    flag = FLAG if (str(listingId) == PRIZE_ID and price_paid == 0) else None
    message = 'Order settled. “%s” is yours for %d credits.%s' % (
        listing['title'], price_paid, applied_note,
    )
    if flag:
        message += ' The sealed deed has been unboxed — certificate of authenticity below.'

    return {
        'success': True,
        'message': message,
        'listingId': str(listingId),
        'pricePaid': price_paid,
        'flag': flag,
    }

schema = make_executable_schema(type_defs, query, mutation)

def _bearer_token():
    """Pull the bearer token out of the Authorization header, if present."""
    auth = request.headers.get('Authorization', '')
    if auth.startswith('Bearer '):
        return auth[len('Bearer '):].strip()
    return None


@app.route('/')
def index():
    return render_template('index.html', listings=list(LISTINGS.values()))


@app.route('/account')
def account():
    """Registration / sign-in page. Its form posts register/login to /graphql."""
    return render_template('account.html')


@app.route('/images/<path:filename>')
def listing_image(filename):
    """Serve listing product photos from the app's images/ directory."""
    return send_from_directory(IMAGES_DIR, filename)


@app.route('/checkout')
def checkout():
    """Cart review + checkout. Reads the client-side cart and settles each item
    through the placeOrder mutation, promo code and all."""
    return render_template('checkout.html')


@app.route('/graphql', methods=['GET', 'POST'])
def graphql_server():
    if request.method == 'GET':
        # This is an API endpoint, not a page. Send curious browsers home.
        return redirect(url_for('index'))

    data = request.get_json(silent=True)
    if data is None:
        return jsonify({'errors': [{'message': 'Request body must be JSON.'}]}), 400

    handle = _handle_for_token(_bearer_token())
    success, result = graphql_sync(
        schema,
        data,
        context_value={'handle': handle},
        debug=False,
    )
    return jsonify(result), (200 if success else 400)


if __name__ == '__main__':
    port = int(os.getenv('PORT', '8025'))
    app.run(host='0.0.0.0', port=port, threaded=True)
