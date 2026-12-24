// Copyright (c) nacar contributors.
//
// This source code is licensed under the MIT license found in the
// LICENSE file in the root directory of this source tree.

//! The trees both engines read: one per line, as `id<TAB>vw<TAB>vh<TAB>html`
//! or as the JSON lines of the Chrome sets (`{"seed":1,"html":"..."}`, with
//! optional `vw` and `vh`). yoga.cpp reads the same format.

/// The width or height of the box the root sits in.
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Avail {
    MinContent,
    MaxContent,
    Definite(f32),
}

/// How a measured leaf gets its size.
#[derive(Clone, PartialEq, Debug)]
pub enum Measure {
    /// `n` boxes of 10 by 10 that wrap as words do.
    Words(u32),
    /// The text of the benchmark: `n` characters of 7 by 18.
    Chars(u32),
    /// Ahem text: every glyph is `size` wide, every line `line` tall, and a
    /// zero width space is the only place a line may break.
    Ahem { size: f32, line: f32, text: String },
    /// Up to two inline blocks 10 high, the text of the text-grid Chrome set.
    Blocks { count: u32, full: f32, longest: f32 },
    /// The text of Yoga's own fixtures: 10 by 10 a character, broken at spaces.
    Intrinsic(String),
    /// A replaced element of a natural size.
    Image { width: f32, height: f32 },
    /// Any text of one font: the baseline of a line, then each word: the space
    /// before it, `None` for a forced break, and its width.
    Text { line: f32, ascent: f32, words: Vec<(Option<f32>, f32)> },
}

/// What an element is to the comparison.
#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Kind {
    /// `class=n`: a box with a row in the answers.
    Node,
    /// `class=m`: `display: contents`, no box and no row.
    Contents,
    /// Anything else: a box that helps, with no row.
    Helper,
}

pub struct Element {
    pub kind: Kind,
    /// Its place in the answers.
    pub index: Option<usize>,
    pub css: Vec<(String, String)>,
    pub measure: Option<Measure>,
    pub children: Vec<usize>,
    /// The leaf that the leaf operations of the benchmark change.
    pub mid: bool,
}

pub struct Case {
    pub id: String,
    pub width: Avail,
    pub height: Avail,
    /// Round the edges of every box, as Chrome's `offsetWidth` does.
    pub round: bool,
    /// The root sits in a block box, as in the sets' pages. Without it the
    /// sizes are the available space of the root itself.
    pub page: bool,
    /// The elements in document order. The first is the root.
    pub elements: Vec<Element>,
}

/// Reads one line. `None` for an empty one.
pub fn parse_line(line: &str) -> Option<Case> {
    if line.trim().is_empty() {
        return None;
    }
    let (id, width, height, html) = if line.starts_with('{') {
        let id = json_value(line, "seed").or_else(|| json_value(line, "id"));
        (
            id.expect("a tree without seed or id"),
            json_value(line, "vw").unwrap_or_default(),
            json_value(line, "vh").unwrap_or_default(),
            json_value(line, "html").expect("a tree without html"),
        )
    } else {
        let mut fields = line.splitn(4, '\t').map(str::to_string);
        (
            fields.next()?,
            fields.next().expect("vw"),
            fields.next().expect("vh"),
            fields.next().expect("html"),
        )
    };
    let (elements, round, page) = parse_html(&html);
    Some(Case {
        id,
        width: avail(&width),
        height: avail(&height),
        round,
        page,
        elements,
    })
}

fn avail(text: &str) -> Avail {
    match text {
        "" | "max" => Avail::MaxContent,
        "min" => Avail::MinContent,
        number => Avail::Definite(number.parse().expect("available space")),
    }
}

/// The value of `"name":` in a flat JSON object: a number or a string.
fn json_value(line: &str, name: &str) -> Option<String> {
    let key = format!("\"{name}\":");
    let rest = line[line.find(&key)? + key.len()..].trim_start();
    let Some(string) = rest.strip_prefix('"') else {
        let end = rest.find([',', '}'])?;
        return Some(rest[..end].trim().to_string());
    };
    let mut out = String::with_capacity(string.len());
    let mut chars = string.chars();
    loop {
        match chars.next()? {
            '"' => return Some(out),
            '\\' => match chars.next()? {
                'n' => out.push('\n'),
                't' => out.push('\t'),
                'r' => out.push('\r'),
                'u' => {
                    let hex: String = chars.by_ref().take(4).collect();
                    out.push(char::from_u32(u32::from_str_radix(&hex, 16).ok()?)?);
                }
                other => out.push(other),
            },
            other => out.push(other),
        }
    }
}

/// The value of an attribute in the inside of a tag, quoted or not.
fn attribute<'a>(tag: &'a str, name: &str) -> Option<&'a str> {
    let mut rest = tag;
    loop {
        let at = rest.find(name)?;
        let before = rest[..at].chars().next_back();
        let after = &rest[at + name.len()..];
        if before.is_none_or(char::is_whitespace) && after.starts_with('=') {
            let value = &after[1..];
            return Some(match value.chars().next() {
                Some(quote @ ('"' | '\'')) => {
                    let quoted = &value[1..];
                    &quoted[..quoted.find(quote)?]
                }
                _ => &value[..value.find(char::is_whitespace).unwrap_or(value.len())],
            });
        }
        rest = after;
    }
}

pub fn declarations(style: &str) -> Vec<(String, String)> {
    style
        .split(';')
        .filter_map(|declaration| declaration.split_once(':'))
        .map(|(name, value)| (name.trim().to_string(), value.trim().to_string()))
        .collect()
}

fn percent_decode(text: &str) -> String {
    let bytes = text.as_bytes();
    let mut out = Vec::with_capacity(bytes.len());
    let mut i = 0;
    while i < bytes.len() {
        if bytes[i] == b'%' && i + 2 < bytes.len() {
            let hex = std::str::from_utf8(&bytes[i + 1..i + 3]).expect("escape");
            out.push(u8::from_str_radix(hex, 16).expect("escape"));
            i += 3;
        } else {
            out.push(bytes[i]);
            i += 1;
        }
    }
    String::from_utf8(out).expect("text in UTF-8")
}

fn parse_measure(text: &str) -> Measure {
    if let Some(count) = text.strip_prefix("words:") {
        return Measure::Words(count.parse().expect("words"));
    }
    if let Some(words) = text.strip_prefix("intrinsic:") {
        return Measure::Intrinsic(percent_decode(words));
    }
    if let Some(count) = text.strip_prefix("chars:") {
        return Measure::Chars(count.parse().expect("chars"));
    }
    if let Some((width, height)) =
        text.strip_prefix("image:").and_then(|t| t.split_once(':'))
    {
        return Measure::Image {
            width: width.parse().expect("a width"),
            height: height.parse().expect("a height"),
        };
    }
    if let Some(text) = text.strip_prefix("text:") {
        let mut fields = text.splitn(3, ':');
        let mut next = || fields.next().expect("a field of text");
        let (line, ascent) = (next(), next());
        let runs: Vec<&str> = next().split(',').collect();
        let number = |t: &str| t.parse::<f32>().expect("a width");
        return Measure::Text {
            line: number(line),
            ascent: number(ascent),
            words: runs
                .iter()
                .enumerate()
                .step_by(2)
                .map(|(i, width)| {
                    let space = if i == 0 { "0" } else { runs[i - 1] };
                    ((space != "/").then(|| number(space)), number(width))
                })
                .collect(),
        };
    }
    let mut fields = text.strip_prefix("ahem:").expect("measure").splitn(3, ':');
    let mut number = || fields.next().and_then(|f| f.parse().ok()).expect("ahem");
    let (size, line) = (number(), number());
    Measure::Ahem {
        size,
        line,
        text: percent_decode(fields.next().expect("ahem text")),
    }
}

fn parse_html(html: &str) -> (Vec<Element>, bool, bool) {
    let mut elements: Vec<Element> = Vec::new();
    let mut open: Vec<usize> = Vec::new();
    let mut round = false;
    let mut page = true;
    for piece in html.split('<').skip(1) {
        let tag = piece.split('>').next().unwrap_or_default();
        if piece.starts_with("/span") {
            continue;
        }
        if tag == "/i" {
            continue;
        }
        if tag.starts_with("i ") {
            let &parent = open.last().expect("a block outside an element");
            let width: f32 = attribute(tag, "style")
                .and_then(|s| declarations(s).into_iter().find(|d| d.0 == "width"))
                .and_then(|d| d.1.trim_end_matches("px").parse().ok())
                .expect("the width of a block");
            let measure = &mut elements[parent].measure;
            *measure = Some(match measure {
                None => Measure::Blocks { count: 1, full: width, longest: width },
                Some(Measure::Blocks { count: 1, full, longest }) => Measure::Blocks {
                    count: 2,
                    full: *full + width,
                    longest: longest.max(width),
                },
                Some(_) => panic!("blocks in a text"),
            });
            continue;
        }
        if piece.starts_with('/') {
            open.pop();
            continue;
        }
        if tag.starts_with("span") {
            let &parent = open.last().expect("a span outside an element");
            let measure = &mut elements[parent].measure;
            *measure = Some(match measure {
                Some(Measure::Words(count)) => Measure::Words(*count + 1),
                None => Measure::Words(1),
                Some(_) => panic!("spans in a text"),
            });
            continue;
        }
        let kind = match attribute(tag, "class") {
            Some("n") => Kind::Node,
            Some("m") => Kind::Contents,
            _ => Kind::Helper,
        };
        round |= attribute(tag, "data-round") == Some("1");
        page &= attribute(tag, "data-page").is_none();
        let index = attribute(tag, "data-i")
            .filter(|_| kind == Kind::Node)
            .map(|i| i.parse().expect("data-i"));
        elements.push(Element {
            kind,
            index,
            css: declarations(attribute(tag, "style").unwrap_or_default()),
            measure: attribute(tag, "data-measure").map(parse_measure),
            children: Vec::new(),
            mid: attribute(tag, "data-mid") == Some("1"),
        });
        let me = elements.len() - 1;
        if let Some(&parent) = open.last() {
            elements[parent].children.push(me);
        }
        open.push(me);
    }
    assert!(open.is_empty(), "unclosed element");
    (elements, round, page)
}
