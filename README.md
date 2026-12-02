# Super Tool — 官方网站

Unreal Engine 插件 **Super Tool** 的产品官网。纯静态站点，零构建，直接部署到 Vercel。

- 产品：Super Tool（UE 5.1 / Win64），**仅在 FAB 销售，源码不公开**
- 语言：简体中文 / English，右上角切换（记忆在 localStorage，可用 `?lang=en` 直达）
- **不显示版本号**：插件持续迭代，版本号很快过期。改动记录在 `devlog.html`，按日期倒序
- 依赖：无框架、无构建步骤、无外部 CDN

## 目录结构

```
super-tool-web/
├── index.html          首页：主视觉、九大模块、场景、快速开始、FAQ 摘要、FAB CTA
├── docs.html           完整文档：安装启用 + 全部蓝图节点 + 路径 / 许可
├── devlog.html         开发日志：按日期的改动时间线
├── faq.html            常见问题：安装、网络、打包路径、授权
├── about.html          关于作者 Vino
├── 404.html            自定义 404
├── vercel.json         静态站点配置（cleanUrls + 缓存 / 安全响应头）
├── robots.txt
├── sitemap.xml
└── assets/
    ├── css/style.css   设计系统与全部样式
    ├── js/main.js      语言切换、移动端导航、代码复制、滚动动画、文档目录高亮
    └── img/            WebP 素材（由 ../super-tool/Marketing 转换而来）
```

## 本地预览

任选一种，**不要**直接双击 HTML（`file://` 下相对路径与语言记忆会有差异）：

```bash
python -m http.server 8080
# 或
npx serve .
```

打开 http://localhost:8080

## 部署

**首选 Netlify**，理由有两条，第二条是硬约束：

1. `*.vercel.app` 在国内被 DNS 污染（实测解析到 `199.96.61.1` 这类黑洞地址，TLS 握手直接失败），国内访客打不开；`*.netlify.app` 解析正常，国内可直连。
2. Vercel 的免费 Hobby 套餐只允许**非商业个人用途**，官方明确把「宣传商品或服务的销售」算作商业用途。本站是付费插件的官网，按条款需要 Pro（$20/月）。Netlify 免费套餐没有这条限制。

配置已经写好：`netlify.toml`（clean URL 重写、缓存与安全头、屏蔽 `.workbuddy` 内部目录）。

### Netlify：命令行

```bash
npm i -g netlify-cli
cd super-tool-web
netlify login
netlify deploy --dir=. --prod
```

首次会问是否创建新站点，选 **Create & configure a new site** 即可。

### Netlify：一键拖拽（最省事）

打开 https://app.netlify.com/drop ，把整个 `super-tool-web` 文件夹拖进去，几秒出链接。之后想绑域名或接 Git 自动部署，再在面板里操作。

### Netlify：Git 自动部署

1. 把本目录推到 Git 仓库。
2. Netlify → **Add new site → Import an existing project** → 选仓库。
3. Build command 留空，Publish directory 填 `.`（`netlify.toml` 已声明，通常自动带出）。
4. Deploy，之后每次 push 自动重建。

### 备选：Vercel

如果只给海外访客看、且愿意上 Pro 套餐，`vercel.json` 也保留着，配置可直接用：

```bash
npm i -g vercel
vercel --prod
```

`.vercelignore` 已排除 `.workbuddy`、README 等非站点文件。

### 更稳的做法：绑自己的域名

免费二级域名（`*.netlify.app`）在国内属于「能用但不稳」。把 `vinofx.com` 的子域（例如 `supertool.vinofx.com`）绑到 Netlify，DNS 直连 Netlify 节点，比二级域名可靠得多，也更有品牌感。绑定后台会自动签发 HTTPS 证书。

## 上线后要改的地方

| 位置 | 说明 |
|---|---|
| 全部 HTML 的 `<link rel="canonical">` 与 `og:image` | 现在写的是占位域名 `https://super-tool.vercel.app`，上线后换成实际域名（Netlify 免费二级域名每次新建都不同，建议直接绑自定义域名） |
| `robots.txt`、`sitemap.xml` | 同上，替换域名 |
| 购买链接 | 统一是 `https://fab.com/s/8cc2582d9a39` |
| 技术支持链接 | `https://vinofx.com/html/about-me` |

批量替换（Git Bash）：

```bash
grep -rl "super-tool.vercel.app" . | xargs sed -i 's|super-tool.vercel.app|你的域名|g'
```

## 内容维护

- **不要往站上加版本号**。全站（页头、文档、CTA）都不出现版本数字，`docs.html` 里也没有版本历史表。要说明"更新了什么"，只往 `devlog.html` 加一条按日期的记录。
- 新增开发日志条目：复制 `devlog.html` 里任意 `<article class="tl-item">`，改日期、标题、标签（`new` 绿 / `imp` 蓝 / `fix` 黄 / `rel` 紫）和 `<li>` 列表，放在时间线**最上方**；最新一条加 `is-new` 类让它高亮。
- 新增蓝图节点：在 `docs.html` 对应模块的表格里加一行即可，节点名用 `<code>` 包裹、说明用双语 `<span data-l="zh">…</span><span data-l="en">…</span>`。
- 新增 FAQ：复制 `faq.html` 里任意 `<details class="faq">` 块。
- 图片素材更新：从 `../super-tool/Marketing` 重新转换 WebP（建议 ≤200KB），覆盖 `assets/img/` 下同名文件。

## 双语实现

不用 JS 注入文案，而是同一份 HTML 里存放两种语言：

```html
<span data-l="zh">中文文案</span><span data-l="en">English copy</span>
```

`html[data-lang]` 控制显示，CSS 隐藏另一种。好处：两种语言都在 DOM 里、SEO 友好、禁用 JS 也至少能看到默认中文。
