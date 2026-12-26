use musubu_primitive::{Float, Integer, PrimitiveType, ToPrimitiveType, Value};

#[cfg(test)]
mod tests;

// Must match sub_system::ScriptValueKind in the host ABI.
#[derive(Clone, Copy, Default)]
#[repr(u32)]
enum Kind {
    #[default]
    Unit,
    Boolean,
    SignedInteger,
    UnsignedInteger,
    Float,
    String,
    Tuple,
    Array,
    Vector,
    Matrix,
    Struct,
    Enum,
    Range,
}

#[derive(Default)]
pub struct Node {
    kind: Kind,
    signed: i64,
    unsigned: u64,
    number: f64,
    text: String,
    type_name: String,
    name: String,
    children: Vec<Node>,
}

#[repr(C)]
pub struct View {
    kind: u32,
    signed: i64,
    unsigned: u64,
    number: f64,
    text: *const u8,
    text_len: usize,
    type_name: *const u8,
    type_len: usize,
    name: *const u8,
    name_len: usize,
    child_count: usize,
}

fn integer(value: &Integer, node: &mut Node) {
    use Integer::*;
    match value {
        Int8(v) => node.signed = i64::from(*v),
        Int16(v) => node.signed = i64::from(*v),
        Int32(v) => node.signed = i64::from(*v),
        Int64(v) => node.signed = *v,
        Uint8(v) => node.unsigned = u64::from(*v),
        Uint16(v) => node.unsigned = u64::from(*v),
        Uint32(v) => node.unsigned = u64::from(*v),
        Uint64(v) => node.unsigned = *v,
    }
    node.kind = if matches!(value, Int8(_) | Int16(_) | Int32(_) | Int64(_)) {
        Kind::SignedInteger
    } else {
        Kind::UnsignedInteger
    };
}

fn children(values: &[Value]) -> Result<Vec<Node>, String> {
    values.iter().map(convert).collect()
}

pub(super) fn convert(value: &Value) -> Result<Node, String> {
    let type_name = match value {
        Value::String(_) => "string".into(),
        Value::Pointer => {
            return Err("Pointer results cannot be transferred to host systems".into());
        }
        _ => value.to_type().to_string(),
    };
    let mut node = Node {
        type_name,
        ..Node::default()
    };
    match value {
        Value::Unit => {}
        Value::Bool(v) => {
            node.kind = Kind::Boolean;
            node.unsigned = u64::from(*v);
        }
        Value::Integer(v) => integer(v, &mut node),
        Value::Float(v) => {
            node.kind = Kind::Float;
            node.number = match v {
                Float::Float32(v) => f64::from(*v),
                Float::Float64(v) => *v,
            };
        }
        Value::String(v) => {
            node.kind = Kind::String;
            node.text = v.clone();
        }
        Value::Tuple { fields, .. } => {
            node.kind = Kind::Tuple;
            node.children = children(fields)?;
        }
        Value::Array { elements, .. } => {
            node.kind = Kind::Array;
            node.children = children(elements)?;
        }
        Value::Vector(v) => {
            node.kind = Kind::Vector;
            node.children = children(&v.components())?;
        }
        // Matrix children are columns, each containing row components.
        Value::Matrix(v) => {
            node.kind = Kind::Matrix;
            node.children = children(&v.columns())?;
        }
        Value::Struct {
            fields,
            struct_type,
        } => {
            node.kind = Kind::Struct;
            node.children = children(fields)?;
            if let PrimitiveType::NamedStruct { name, fields } = struct_type {
                node.type_name = name.clone();
                for (child, (name, _)) in node.children.iter_mut().zip(fields) {
                    child.name = name.clone();
                }
            }
        }
        Value::Enum {
            variant,
            fields,
            enum_type,
        } => {
            node.kind = Kind::Enum;
            node.unsigned = *variant as u64;
            node.children = children(fields)?;
            if let PrimitiveType::NamedEnum { name, variants } = enum_type {
                node.type_name = name.clone();
                if let Some(v) = variants.get(*variant) {
                    node.text = v.name.clone();
                    for (child, (name, _)) in node.children.iter_mut().zip(&v.fields) {
                        child.name = name.clone();
                    }
                }
            }
        }
        Value::Range {
            start,
            end,
            inclusive,
        } => {
            node.kind = Kind::Range;
            node.unsigned = u64::from(*inclusive);
            node.children =
                children(&[Value::Integer(start.clone()), Value::Integer(end.clone())])?;
        }
        Value::Pointer => unreachable!(),
    }
    Ok(node)
}

impl Node {
    pub(super) fn child(&self, index: usize) -> Option<&Self> {
        self.children.get(index)
    }

    pub(super) fn view(&self) -> View {
        View {
            kind: self.kind as u32,
            signed: self.signed,
            unsigned: self.unsigned,
            number: self.number,
            text: self.text.as_ptr(),
            text_len: self.text.len(),
            type_name: self.type_name.as_ptr(),
            type_len: self.type_name.len(),
            name: self.name.as_ptr(),
            name_len: self.name.len(),
            child_count: self.children.len(),
        }
    }
}
