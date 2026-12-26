use crate::Node;
use crate::value::convert;
use musubu_ast::{ASTNode, Item};
use musubu_cache::Allocator;
use musubu_engine::MusubuEngine;
use musubu_primitive::Value;

pub(super) fn execute(source: &str) -> Result<Node, String> {
    // A fresh engine prevents stale functions from a previous successful run surviving errors.
    let mut engine = MusubuEngine::new();
    if !musubu_driver::compile_with_filename(&mut engine, "script", source) {
        return Err(engine.compile_error().to_owned());
    }
    let tokens = musubu_lexer::tokenize(source).map_err(|e| format!("{e:?}"))?;
    let ast = musubu_parser::parse(&tokens).map_err(|e| format!("{e:?}"))?;
    let main = ast.iter().find_map(|node| match node.as_ref() {
        ASTNode::Item { item, .. } => match &item.node {
            Item::Function {
                name, params, body, ..
            } if name == "main" => Some((params, body)),
            _ => None,
        },
        _ => None,
    });
    match main {
        Some((params, body)) if params.is_empty() && body.is_some() => {}
        _ => return Err("Define an argument-free function: fn main() { ... }".into()),
    }
    // Musubu's resolver allocates by module-qualified name, not source declaration order.
    let entry = engine
        .get_cache()
        .get_function_allocator()
        .alloc("musubu::main".into());
    let value = engine
        .run_function(entry, vec![])
        .map_err(|e| format!("Runtime error: {e:?}"))?;
    convert(&value.unwrap_or(Value::Unit))
}
