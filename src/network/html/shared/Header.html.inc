<header class="brand">
  <div class="brand-inner">
    <a class="brand-link" href="/" aria-label="CrossPoint Reader home"
      ><img src="/assets/crosspoint-icon.svg" alt="" width="24" height="24" /><span class="brand-name">CrossPoint Reader</span></a
    >
    <nav class="nav-links">
      <a href="/">Home</a>
      <a href="/files">Files</a>
      <a href="/settings">Settings</a>
      <a href="/fonts">Fonts</a>
      <a href="/plugins">Plugins</a>
    </nav>
  </div>
  <script>
    // The server sets cpPlugins=1 on every page while plugins are enabled.
    if (!document.cookie.split('; ').includes('cpPlugins=1')) {
      document.querySelectorAll('.brand a[href="/plugins"]').forEach((a) => a.remove());
    }
    document.querySelector('.nav-links a[href="' + location.pathname + '"]')?.setAttribute('aria-current', 'page');
  </script>
</header>
