const TM = {
    TOKEN_KEY: 'tm_token',
    USER_KEY: 'tm_user',
    CART_KEY: 'tm_cart',

    /* --- auth token --- */
    getToken() { return localStorage.getItem(this.TOKEN_KEY); },
    getUser() { return localStorage.getItem(this.USER_KEY); },
    setAuth(token, user) {
        localStorage.setItem(this.TOKEN_KEY, token);
        localStorage.setItem(this.USER_KEY, user);
    },
    clearAuth() {
        localStorage.removeItem(this.TOKEN_KEY);
        localStorage.removeItem(this.USER_KEY);
    },

    /* --- shopping cart --- */
    getCart() {
        try { return JSON.parse(localStorage.getItem(this.CART_KEY)) || []; }
        catch (e) { return []; }
    },
    setCart(ids) { localStorage.setItem(this.CART_KEY, JSON.stringify(ids)); },
    addToCart(id) {
        const cart = this.getCart();
        cart.push(String(id));
        this.setCart(cart);
    },
    removeFromCart(index) {
        const cart = this.getCart();
        cart.splice(index, 1);
        this.setCart(cart);
    },
    clearCart() { localStorage.removeItem(this.CART_KEY); },

    /* --- GraphQL API --- */
    async gql(query, variables) {
        const headers = { 'Content-Type': 'application/json' };
        const token = this.getToken();
        if (token) headers['Authorization'] = 'Bearer ' + token;
        const res = await fetch('/graphql', {
            method: 'POST',
            headers,
            body: JSON.stringify({ query, variables: variables || {} }),
        });
        return res.json();
    },

    /* --- little corner popup notification --- */
    toast(message) {
        let el = document.getElementById('tm-toast');
        if (!el) {
            el = document.createElement('div');
            el.id = 'tm-toast';
            el.className = 'toast';
            document.body.appendChild(el);
        }
        el.textContent = message;
        // restart the show/hide animation even on rapid re-clicks
        el.classList.remove('show');
        void el.offsetWidth;
        el.classList.add('show');
        clearTimeout(this._toastTimer);
        this._toastTimer = setTimeout(() => el.classList.remove('show'), 2600);
    },

    /* --- header account strip + cart badge --- */
    async renderHeader() {
        const strip = document.getElementById('account-strip');
        if (!strip) return;
        const cartCount = this.getCart().length;
        const token = this.getToken();

        if (!token) {
            strip.innerHTML =
                '<span>Not signed in &mdash; <a class="strip-link" href="/account">open a FutureBank account</a></span>' +
                '<span><a class="strip-link" href="/checkout">🛒 Cart (' + cartCount + ')</a></span>';
            return;
        }

        // Signed in: fetch a fresh balance through the API.
        let handle = this.getUser() || 'shopper';
        let balance = '—';
        try {
            const data = await this.gql('{ myAccount { handle balanceCredits } }');
            if (data && data.data && data.data.myAccount) {
                handle = data.data.myAccount.handle;
                balance = data.data.myAccount.balanceCredits.toLocaleString();
            } else {
                // token no longer valid
                this.clearAuth();
                return this.renderHeader();
            }
        } catch (e) { /* offline; show cached */ }

        strip.innerHTML =
            '<span>FUTUREBANK: <span class="hl">' + handle + '</span> &middot; ' +
                '<span class="hl">' + balance + '</span> credits</span>' +
            '<span>' +
                '<a class="strip-link" href="/checkout">🛒 Cart (' + cartCount + ')</a> &middot; ' +
                '<a class="strip-link" href="#" id="signout">Sign out</a>' +
            '</span>';

        const so = document.getElementById('signout');
        if (so) so.addEventListener('click', (e) => {
            e.preventDefault();
            this.clearAuth();
            this.renderHeader();
        });
    },
};

document.addEventListener('DOMContentLoaded', () => TM.renderHeader());
